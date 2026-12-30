/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * EnterCriticalSection's and LeaveCriticalSection's own code (ADR-1000): the
 * bytes that KERNEL32's image gets, run one instruction at a time, in every
 * order in which a program's threads can take their turns on one processor.
 * Two threads must never have a section at once, and none may wait for ever,
 * also where one is ended while it waits. A mistake here shows once in many
 * hours of a machine's time, so no test that boots one can be relied on for it.
 *
 * The kernel's part in it is a stand-in: sections.c has the real one, which
 * thread.critsec and its kin run.
 */
#include "host_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "user_startup.h"

#ifdef FOREVER95_STARTUP_CODE

#define STRINGIFY_VALUE(value) #value
#define STRINGIFY(value) STRINGIFY_VALUE(value)

/* Where the test has the code, the structure and a thread's stack; the rest is where a program has
 * it. */
#define CODE 0x00100000U
#define STRUCTURE 0x00500000U
#define STACK 0x00700000U

#define INDEX 5U
#define ENTRIES 256U
#define NAME (0x80000000U | (3U << 15) | INDEX)

/* What a caller has in the registers, to see which of them come back. */
#define CALLERS_ECX 0xC1C1C1C1U
#define CALLERS_EDX 0xD2D2D2D2U

#define THREADS_MOST 4U
#define STACK_WORDS 10U
/* No thread is inside either function. */
#define OUTSIDE 0U

#define STATES_MOST 400000U
#define TABLE_SIZE (1U << 20)

/* More than two such calls need: a fifth over what they take. */
#define PAIR_INSTRUCTIONS_MOST 48U

typedef enum
{
    ThreadRuns,
    ThreadWaits,
    ThreadDone,
    ThreadEnded
} thread_state_t;

/* Words alone, so that two of them are the same when their bytes are. */
typedef struct
{
    uint32_t eip;
    uint32_t eax;
    uint32_t ecx;
    uint32_t edx;
    uint32_t zero;
    uint32_t negative;
    uint32_t below;
    /* The word of the stack that ESP is at. */
    uint32_t top;
    uint32_t stack[STACK_WORDS];
    /* How far it is in its plan, and how often it has entered and not left. */
    uint32_t at;
    uint32_t depth;
    uint32_t state;
} Runner;

typedef struct
{
    uint32_t wanted;
    uint32_t owner;
    uint32_t again;
    /* The kernel's: the section kept for whoever asks next, and who waits, the first first. */
    uint32_t handed;
    uint32_t waiting;
    uint32_t queue[THREADS_MOST];
    Runner runners[THREADS_MOST];
} State;

typedef enum
{
    StepOwn,
    /* It read or wrote what the other threads see. */
    StepShared,
    StepKernel,
    StepRaise,
    StepReturned
} step_t;

/* With room behind it for the longest instruction, should one begin at its last byte. */
static uint8_t code[USER_STARTUP_CODE_SIZE + 10U];

/* What the structure and the table say, which no thread changes. */
static uint32_t debug_info;
static uint32_t named;
static uint32_t entry_name;

static uint32_t instructions;
static bool strange;

static uint32_t word_at(uint32_t place)
{
    uint32_t value;

    memcpy(&value, &code[place], sizeof(value));

    return value;
}

static uint32_t *stack_word(Runner *runner, uint32_t address)
{
    uint32_t word = (address - STACK) / sizeof(uint32_t);

    if (address < STACK || address % sizeof(uint32_t) != 0 || word >= STACK_WORDS) {
        return NULL;
    }

    return &runner->stack[word];
}

/* The section's words that every thread sees, or NULL for any other address. */
static uint32_t *shared_word(State *state, uint32_t address)
{
    switch (address - USER_SECTIONS - (INDEX << USER_SECTION_SIZE_SHIFT)) {
    case USER_SECTION_WANTED:
        return &state->wanted;
    case USER_SECTION_OWNER:
        return &state->owner;
    case USER_SECTION_AGAIN:
        return &state->again;
    default:
        return NULL;
    }
}

static uint32_t read_word(State *state, uint32_t who, uint32_t address)
{
    const uint32_t *word = shared_word(state, address);

    if (word == NULL) {
        word = stack_word(&state->runners[who], address);
    }
    if (word != NULL) {
        return *word;
    }

    switch (address) {
    case STRUCTURE + CRITICAL_SECTION_DEBUG_INFO:
        return debug_info;
    case STRUCTURE + CRITICAL_SECTION_OWNING_THREAD:
        return named;
    case USER_STARTUP_BLOCK + USER_STARTUP_SECTION_COUNT:
        return ENTRIES;
    case USER_RUNNING + USER_RUNNING_TID:
        return who + 1U;
    case USER_SECTIONS + (INDEX << USER_SECTION_SIZE_SHIFT) + USER_SECTION_NAME:
        return entry_name;
    default:
        strange = true;
        return 0;
    }
}

static void write_word(State *state, uint32_t who, uint32_t address, uint32_t value)
{
    uint32_t *word = shared_word(state, address);

    if (word == NULL) {
        word = stack_word(&state->runners[who], address);
    }
    if (word == NULL) {
        strange = true;
        return;
    }
    *word = value;
}

static void push(Runner *runner, uint32_t value)
{
    if (runner->top == 0) {
        strange = true;
        return;
    }
    runner->stack[--runner->top] = value;
}

static uint32_t pop(Runner *runner)
{
    if (runner->top >= STACK_WORDS) {
        strange = true;
        return 0;
    }

    return runner->stack[runner->top++];
}

static void set_flags(Runner *runner, uint32_t result)
{
    runner->zero = result == 0;
    runner->negative = result >> 31;
}

static uint32_t *register_named(Runner *runner, uint32_t number)
{
    static uint32_t none;

    switch (number) {
    case 0:
        return &runner->eax;
    case 1:
        return &runner->ecx;
    case 2:
        return &runner->edx;
    default:
        strange = true;
        return &none;
    }
}

/* An instruction's operand in memory or in a register, and how long the bytes that name it are. */
typedef struct
{
    bool in_memory;
    uint32_t address;
    uint32_t number;
    uint32_t field;
    uint32_t size;
} Operand;

static Operand operand_at(Runner *runner, uint32_t place)
{
    uint8_t modrm = code[place];
    uint32_t base = modrm & 7U;
    Operand operand = {(modrm >> 6) != 3, 0, base, (modrm >> 3) & 7U, 1};

    if (!operand.in_memory) {
        return operand;
    }
    if (base == 4) {
        /* ESP alone, which is all that the code has of the longer form. */
        strange = strange || code[place + 1] != 0x24;
        operand.address = STACK + runner->top * (uint32_t) sizeof(uint32_t);
        operand.size = 2;
    } else if (base == 5 && (modrm >> 6) == 0) {
        operand.address = word_at(place + 1);
        operand.size = 5;
        return operand;
    } else {
        operand.address = *register_named(runner, base);
    }
    if ((modrm >> 6) == 1) {
        operand.address += (uint32_t) (int8_t) code[place + operand.size];
        operand.size += 1;
    } else if ((modrm >> 6) == 2) {
        operand.address += word_at(place + operand.size);
        operand.size += 4;
    }

    return operand;
}

static uint32_t value_of(State *state, uint32_t who, const Operand *operand)
{
    return operand->in_memory ? read_word(state, who, operand->address)
                              : *register_named(&state->runners[who], operand->number);
}

static void set_value(State *state, uint32_t who, const Operand *operand, uint32_t value)
{
    if (operand->in_memory) {
        write_word(state, who, operand->address, value);
    } else {
        *register_named(&state->runners[who], operand->number) = value;
    }
}

static void compare(Runner *runner, uint32_t left, uint32_t right)
{
    set_flags(runner, left - right);
    runner->below = left < right;
}

static bool condition_holds(const Runner *runner, uint32_t condition)
{
    switch (condition) {
    case 0x3:
        return !runner->below;
    case 0x4:
        return runner->zero;
    case 0x5:
        return !runner->zero;
    case 0x9:
        return !runner->negative;
    default:
        strange = true;
        return false;
    }
}

/* The few instructions that the two functions are made of; any other is strange. */
static step_t step(State *state, uint32_t who)
{
    Runner *runner = &state->runners[who];
    uint32_t place = runner->eip - CODE;

    if (place >= USER_STARTUP_CODE_SIZE) {
        strange = true;
        return StepOwn;
    }

    uint8_t opcode = code[place++];
    step_t made = StepOwn;
    Operand operand = {false, 0, 0, 0, 0};

    instructions++;
    switch (opcode) {
    case 0x39:
    case 0x3B:
    case 0x81:
    case 0x83:
    case 0x85:
    case 0x89:
    case 0x8B:
    case 0xC1:
    case 0xC7:
    case 0xFF:
        operand = operand_at(runner, place);
        place += operand.size;
        break;
    default:
        break;
    }
    if (operand.in_memory && shared_word(state, operand.address) != NULL) {
        made = StepShared;
    }

    uint32_t value;

    switch (opcode) {
    case 0x39:
        compare(runner, value_of(state, who, &operand), *register_named(runner, operand.field));
        break;
    case 0x3B:
        compare(runner, *register_named(runner, operand.field), value_of(state, who, &operand));
        break;
    case 0x81:
        /* AND with a word. */
        strange = strange || operand.field != 4;
        value = value_of(state, who, &operand) & word_at(place);
        set_value(state, who, &operand, value);
        set_flags(runner, value);
        runner->below = 0;
        place += 4;
        break;
    case 0x83:
        /* A comparison with a byte. */
        strange = strange || operand.field != 7;
        compare(runner, value_of(state, who, &operand), (uint32_t) (int8_t) code[place]);
        place += 1;
        break;
    case 0x85:
        set_flags(runner, value_of(state, who, &operand) & *register_named(runner, operand.field));
        runner->below = 0;
        break;
    case 0x89:
        set_value(state, who, &operand, *register_named(runner, operand.field));
        break;
    case 0x8B:
        *register_named(runner, operand.field) = value_of(state, who, &operand);
        break;
    case 0xC1:
        strange = strange || operand.field != 4;
        value = value_of(state, who, &operand) << code[place];
        set_value(state, who, &operand, value);
        set_flags(runner, value);
        place += 1;
        break;
    case 0xC7:
        strange = strange || operand.field != 0;
        set_value(state, who, &operand, word_at(place));
        place += 4;
        break;
    case 0xFF:
        /* INC and DEC, which leave the carry alone. */
        strange = strange || operand.field > 1;
        value = value_of(state, who, &operand) + (operand.field == 0 ? 1U : 0xFFFFFFFFU);
        set_value(state, who, &operand, value);
        set_flags(runner, value);
        break;
    case 0xA1:
        runner->eax = read_word(state, who, word_at(place));
        place += 4;
        break;
    case 0xB8:
        runner->eax = word_at(place);
        place += 4;
        break;
    case 0x51:
    case 0x52:
        push(runner, *register_named(runner, opcode - 0x50U));
        break;
    case 0x59:
    case 0x5A:
        *register_named(runner, opcode - 0x58U) = pop(runner);
        break;
    case 0x6A:
        push(runner, (uint32_t) (int8_t) code[place]);
        place += 1;
        break;
    case 0x68:
        push(runner, word_at(place));
        place += 4;
        break;
    case 0x73:
    case 0x74:
    case 0x75:
    case 0x79:
        value = (uint32_t) (int8_t) code[place];
        place += 1U + (condition_holds(runner, opcode & 0xFU) ? value : 0U);
        break;
    case 0xEB:
        place += 1U + (uint32_t) (int8_t) code[place];
        break;
    case 0xC2:
        strange = strange || code[place] != sizeof(uint32_t) || code[place + 1] != 0 ||
                  pop(runner) != OUTSIDE || pop(runner) != STRUCTURE || runner->top != STACK_WORDS;
        runner->eip = OUTSIDE;
        return StepReturned;
    case 0xCD:
        strange = strange || code[place] != 0x30;
        place += 1;
        made = StepKernel;
        break;
    case 0xE8:
        /* Whom it calls is in EIP then, and the arguments on the stack. */
        place += 4U + word_at(place);
        made = StepRaise;
        break;
    default:
        strange = true;
        break;
    }
    runner->eip = CODE + place;

    return made;
}

static void call_begins(Runner *runner, uint32_t function)
{
    memset(runner->stack, 0, sizeof(runner->stack));
    runner->top = STACK_WORDS - 2U;
    runner->stack[runner->top] = OUTSIDE;
    runner->stack[runner->top + 1U] = STRUCTURE;
    runner->eip = CODE + function;
    runner->eax = 0;
    runner->ecx = CALLERS_ECX;
    runner->edx = CALLERS_EDX;
}

/* Of a thread between two calls only its plan is left, or the same state would look like many. */
static void call_ends(Runner *runner, bool entered)
{
    strange = strange || runner->edx != CALLERS_EDX || (!entered && runner->ecx != CALLERS_ECX);
    runner->eax = 0;
    runner->ecx = 0;
    runner->edx = 0;
    runner->zero = 0;
    runner->negative = 0;
    runner->below = 0;
    memset(runner->stack, 0, sizeof(runner->stack));
    runner->depth += entered ? 1U : 0U;
}

/* What sections.c does at the two calls. */
static void serve(State *state, uint32_t who)
{
    Runner *runner = &state->runners[who];

    strange = strange || runner->edx != NAME;
    if (runner->eax == SYSCALL_SECTION_WAIT) {
        if (state->handed) {
            state->handed = 0;
        } else {
            state->queue[state->waiting++] = who;
            runner->state = ThreadWaits;
        }
        runner->eax = 1;
    } else if (runner->eax == SYSCALL_SECTION_NEXT) {
        if (state->waiting == 0) {
            state->handed = 1;
            return;
        }
        state->runners[state->queue[0]].state = ThreadRuns;
        state->waiting--;
        memmove(&state->queue[0], &state->queue[1], state->waiting * sizeof(state->queue[0]));
        state->queue[state->waiting] = 0;
    } else {
        strange = true;
    }
}

/*
 * A thread goes on up to its next step that others can see: all that lies
 * between two such steps is the same to them in whatever order it is done.
 */
static void go_on(State *state, uint32_t who, const char *plan)
{
    Runner *runner = &state->runners[who];

    while (!strange) {
        if (runner->eip == OUTSIDE) {
            char next = plan[runner->at];

            if (next == '\0') {
                runner->state = ThreadDone;
                return;
            }
            runner->at++;
            if (next == 'L') {
                runner->depth--;
            }
            call_begins(runner,
                        next == 'E' ? USER_STARTUP_ENTER_SECTION : USER_STARTUP_LEAVE_SECTION);
        }

        switch (step(state, who)) {
        case StepOwn:
            break;
        case StepShared:
            return;
        case StepKernel:
            serve(state, who);
            return;
        case StepReturned:
            call_ends(runner, plan[runner->at - 1U] == 'E');
            return;
        case StepRaise:
        default:
            strange = true;
            return;
        }
    }
}

static void end_waiting(State *state, uint32_t who)
{
    uint32_t left = 0;

    for (uint32_t i = 0; i < state->waiting; i++) {
        if (state->queue[i] != who) {
            state->queue[left++] = state->queue[i];
        }
    }
    for (uint32_t i = left; i < state->waiting; i++) {
        state->queue[i] = 0;
    }
    state->waiting = left;
    state->runners[who].state = ThreadEnded;
}

static State *states;
static uint32_t states_len;
static uint32_t *table;

/* Every state once, in the order they were found. */
static bool note(const State *state)
{
    const uint8_t *bytes = (const uint8_t *) state;
    uint32_t hash = 2166136261U;

    for (size_t i = 0; i < sizeof(*state); i++) {
        hash = (hash ^ bytes[i]) * 16777619U;
    }
    for (uint32_t at = hash % TABLE_SIZE;; at = (at + 1U) % TABLE_SIZE) {
        if (table[at] == 0) {
            if (states_len == STATES_MOST) {
                return false;
            }
            states[states_len++] = *state;
            table[at] = states_len;
            return true;
        }
        if (memcmp(&states[table[at] - 1U], state, sizeof(*state)) == 0) {
            return true;
        }
    }
}

static uint32_t threads_inside(const State *state)
{
    uint32_t inside = 0;

    for (uint32_t i = 0; i < THREADS_MOST; i++) {
        inside += state->runners[i].depth != 0 && state->runners[i].state != ThreadEnded;
    }

    return inside;
}

#define NOBODY THREADS_MOST

/*
 * Every order in which the threads can go through their plans, E an Enter and
 * L a Leave; @p ended is one that may be ended whenever it waits. What went
 * wrong first, or NULL.
 */
static const char *explore(const char *const *plans, uint32_t threads, uint32_t ended)
{
    State first;

    memset(&first, 0, sizeof(first));
    memset(table, 0, TABLE_SIZE * sizeof(*table));
    first.wanted = USER_SECTION_UNWANTED;
    for (uint32_t i = threads; i < THREADS_MOST; i++) {
        first.runners[i].state = ThreadDone;
    }
    debug_info = CRITICAL_SECTION_SET_UP;
    named = NAME;
    entry_name = NAME;
    strange = false;
    states_len = 0;
    (void) note(&first);

    for (uint32_t at = 0; at < states_len; at++) {
        bool moved = false;
        bool waits = false;

        if (threads_inside(&states[at]) > 1U) {
            return "two threads have it";
        }
        for (uint32_t who = 0; who < threads; who++) {
            State next = states[at];

            waits = waits || next.runners[who].state == ThreadWaits;
            if (next.runners[who].state == ThreadRuns) {
                go_on(&next, who, plans[who]);
            } else if (next.runners[who].state == ThreadWaits && who == ended) {
                end_waiting(&next, who);
            } else {
                continue;
            }
            moved = true;
            if (strange) {
                return "the code does what it has no business to do";
            }
            if (!note(&next)) {
                return "too many states";
            }
        }
        if (!moved && waits) {
            return "one waits for ever";
        }
    }

    return NULL;
}

static void expect_right(const char *what, const char *const *plans, uint32_t threads,
                         uint32_t ended)
{
    const char *wrong = explore(plans, threads, ended);

    host_expect_string(what, wrong != NULL ? wrong : "right", "right");
    /* An order is a choice among threads at every step: a handful of states is no search. */
    host_expect("  and there was something to choose", states_len > 1000U);
}

static void test_every_order(void)
{
    static const char *const twice[] = {"ELEL", "ELEL", "ELEL"};
    static const char *const again[] = {"EELL", "EELL", "EELL"};
    static const char *const four[] = {"EL", "EL", "EL", "EL"};
    static const char *const last_ended[] = {"ELEL", "ELEL", "EL"};

    expect_right("three threads, twice each", twice, 3, NOBODY);
    expect_right("three that enter it again inside", again, 3, NOBODY);
    expect_right("four threads", four, 4, NOBODY);
    expect_right("one ended while it waits", last_ended, 3, 2);
}

/* One call by one thread, up to its end or to the kernel; what is to be seen of it stays in @p
 * state. */
static step_t call(State *state, uint32_t who, uint32_t function)
{
    step_t made;

    strange = false;
    instructions = 0;
    call_begins(&state->runners[who], function);
    do {
        made = step(state, who);
    } while (!strange && (made == StepOwn || made == StepShared));

    return made;
}

static State free_section(void)
{
    State state;

    memset(&state, 0, sizeof(state));
    state.wanted = USER_SECTION_UNWANTED;
    debug_info = CRITICAL_SECTION_SET_UP;
    named = NAME;
    entry_name = NAME;

    return state;
}

static bool is_entry(const State *state, uint32_t wanted, uint32_t owner, uint32_t again)
{
    return state->wanted == wanted && state->owner == owner && state->again == again;
}

/* With nobody else there the kernel hears of nothing, and few instructions do it. */
static void test_alone(void)
{
    State state = free_section();
    uint32_t taken;

    host_expect("a free one is taken",
                call(&state, 0, USER_STARTUP_ENTER_SECTION) == StepReturned && !strange &&
                    is_entry(&state, 0, 1, 0));
    host_expect("  EDX kept", state.runners[0].edx == CALLERS_EDX);
    taken = instructions;
    host_expect("  once more", call(&state, 0, USER_STARTUP_ENTER_SECTION) == StepReturned &&
                                   is_entry(&state, 0, 1, 1));
    host_expect("  another's leave changes nothing",
                call(&state, 1, USER_STARTUP_LEAVE_SECTION) == StepReturned &&
                    is_entry(&state, 0, 1, 1));
    host_expect("  left once", call(&state, 0, USER_STARTUP_LEAVE_SECTION) == StepReturned &&
                                   !strange && is_entry(&state, 0, 1, 0));
    host_expect("  and free", call(&state, 0, USER_STARTUP_LEAVE_SECTION) == StepReturned &&
                                  is_entry(&state, USER_SECTION_UNWANTED, 0, 0));
    host_expect("  ECX and EDX kept",
                state.runners[0].ecx == CALLERS_ECX && state.runners[0].edx == CALLERS_EDX);
    host_expect("  in few instructions", taken + instructions <= PAIR_INSTRUCTIONS_MOST);
}

/* Whether the call went to the kernel as the export's own, the argument where a thunk has it. */
static bool is_left_to_kernel(State *state, uint32_t function, uint32_t id)
{
    const Runner *runner = &state->runners[0];

    return call(state, 0, function) == StepKernel && !strange && runner->eax == id &&
           runner->top == STACK_WORDS - 2U && runner->stack[runner->top + 1U] == STRUCTURE &&
           is_entry(state, USER_SECTION_UNWANTED, 0, 0);
}

static void expect_left_to_kernel(const char *what)
{
    State state = free_section();

    if (strcmp(what, "another's name") == 0) {
        entry_name = NAME + (1U << 15);
    } else if (strcmp(what, "a freed entry") == 0) {
        entry_name = 0;
    } else {
        named = (NAME & ~(uint32_t) USER_SECTION_INDEX_MASK) | ENTRIES;
    }
    host_expect(what, is_left_to_kernel(&state, USER_STARTUP_ENTER_SECTION,
                                        USER_STARTUP_SYSCALL_ENTER_SECTION) &&
                          is_left_to_kernel(&state, USER_STARTUP_LEAVE_SECTION,
                                            USER_STARTUP_SYSCALL_LEAVE_SECTION));
}

/* The address that a jump at a place of the code leads to. */
static uint32_t jump_target(uint32_t place)
{
    return code[place] == 0xE9   ? CODE + place + 5U + word_at(place + 1U)
           : code[place] == 0xEB ? CODE + place + 2U + (uint32_t) (int8_t) code[place + 1U]
                                 : 0;
}

/* What the kernel does not know either is an exception, raised as a program would raise it. */
static void test_unknown(void)
{
    State state = free_section();
    Runner *runner = &state.runners[0];
    step_t made;

    expect_left_to_kernel("another's name");
    expect_left_to_kernel("a freed entry");
    expect_left_to_kernel("a name past the table");

    state = free_section();
    debug_info = 0;
    host_expect("one never set up is no business of Leave's",
                call(&state, 0, USER_STARTUP_LEAVE_SECTION) == StepReturned && !strange);
    host_expect(
        "  and Enter asks the kernel",
        is_left_to_kernel(&state, USER_STARTUP_ENTER_SECTION, USER_STARTUP_SYSCALL_ENTER_SECTION));
    runner->eax = 0;
    do {
        made = step(&state, 0);
    } while (!strange && made == StepOwn);
    host_expect("  whose no is an access violation",
                made == StepRaise && !strange &&
                    runner->eip == jump_target(USER_STARTUP_RAISE_EXCEPTION) &&
                    runner->stack[runner->top] == SEH_STATUS_ACCESS_VIOLATION &&
                    runner->stack[runner->top + 1U] == 0 && runner->stack[runner->top + 2U] == 0 &&
                    runner->stack[runner->top + 3U] == 0);
}

static bool read_code(void)
{
    FILE *file = fopen(STRINGIFY(FOREVER95_STARTUP_CODE), "rb");

    if (file == NULL) {
        return false;
    }

    size_t size = fread(code, 1, USER_STARTUP_CODE_SIZE, file);
    bool whole = size == USER_STARTUP_CODE_SIZE && fgetc(file) == EOF;

    (void) fclose(file);

    return whole;
}

void test_section_code(void)
{
    states = malloc(STATES_MOST * sizeof(*states));
    table = malloc(TABLE_SIZE * sizeof(*table));
    host_expect("KERNEL32's own code, as the image gets it", read_code());
    if (states != NULL && table != NULL && host_failures() == 0) {
        test_alone();
        test_unknown();
        test_every_order();
    } else {
        host_expect("room for the search", states != NULL && table != NULL);
    }
    free(states);
    free(table);
}

#else

void test_section_code(void)
{
    host_expect("built with the path of KERNEL32's own code", false);
}

#endif
