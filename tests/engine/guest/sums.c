/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A 32-bit program for a guest (test_program.c): work of the kind that real
 * ones do, as a compiler for the 386 writes it, with each answer said in a
 * line. Primes, a sort and a checksum; the string instructions, upwards,
 * downwards and to where they stop; and the x87, set to a double's precision
 * as Windows' own programs set it, so that it has one right answer. It asks
 * its host with INT 21h, as a DOS program: AH 40h writes, 4Ch ends.
 */
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef unsigned long long u64;

#define PRIMES_TO 5000U
#define SORTED 600U
#define TERMS 400U
#define SIDE 6U

static char line[80];
static u32 length;
static u8 bytes[4096];
static u32 numbers[SORTED];

static void ask(u32 eax, u32 ecx, const void *edx)
{
    __asm__ volatile("int $0x21" : "+a"(eax), "+c"(ecx), "+d"(edx) : : "memory", "cc");
}

static void say(const char *text)
{
    while (*text != '\0') {
        line[length++] = *text++;
    }
}

static void say_hex(u32 value)
{
    for (int shift = 28; shift >= 0; shift -= 4) {
        line[length++] = "0123456789ABCDEF"[(value >> shift) & 15U];
    }
}

static void say_end(void)
{
    line[length++] = '\n';
    ask(0x4000, length, line);
    length = 0;
}

static void say_number(const char *name, u32 value)
{
    say(name);
    say_hex(value);
    say_end();
}

/* The number's own bits, so that nothing is lost in writing it. */
static void say_double(const char *name, double value)
{
    union
    {
        double value;
        u32 half[2];
    } bits = {value};

    say(name);
    say_hex(bits.half[1]);
    say_hex(bits.half[0]);
    say_end();
}

static u32 next(u32 *state)
{
    *state = *state * 1103515245U + 12345U;

    return *state >> 16;
}

static void primes(void)
{
    u32 count = 0;
    u32 sum = 0;

    for (u32 at = 0; at < PRIMES_TO / 8U + 1U; at++) {
        bytes[at] = 0;
    }
    for (u32 at = 2; at < PRIMES_TO; at++) {
        if ((bytes[at / 8U] >> (at % 8U)) & 1U) {
            continue;
        }
        count++;
        sum += at;
        for (u32 multiple = at * at; multiple < PRIMES_TO; multiple += at) {
            bytes[multiple / 8U] |= (u8) (1U << (multiple % 8U));
        }
    }
    say_number("primes ", count);
    say_number("sum ", sum);
}

static void sort(u32 low, u32 high)
{
    u32 middle = numbers[(low + high) / 2U];
    u32 left = low;
    u32 right = high;

    while (left <= right) {
        while (numbers[left] < middle) {
            left++;
        }
        while (numbers[right] > middle) {
            right--;
        }
        if (left <= right) {
            u32 kept = numbers[left];

            numbers[left++] = numbers[right];
            numbers[right--] = kept;
        }
    }
    if (low < right) {
        sort(low, right);
    }
    if (left < high) {
        sort(left, high);
    }
}

static u32 checksum(const void *from, u32 size)
{
    const u8 *at = from;
    u32 value = 0xFFFFFFFFU;

    while (size-- != 0) {
        value ^= *at++;
        for (int bit = 0; bit < 8; bit++) {
            value = (value >> 1) ^ ((value & 1U) != 0 ? 0xEDB88320U : 0);
        }
    }

    return ~value;
}

static void sorting(void)
{
    u32 state = 1;
    u32 wrong = 0;
    u64 product = 1;

    for (u32 at = 0; at < SORTED; at++) {
        numbers[at] = next(&state) << 7 ^ next(&state);
        product = product * (numbers[at] | 1U) + at;
    }
    say_number("mixed ", checksum(numbers, sizeof(numbers)));
    sort(0, SORTED - 1U);
    for (u32 at = 1; at < SORTED; at++) {
        wrong += numbers[at - 1U] > numbers[at];
    }
    say_number("sorted ", checksum(numbers, sizeof(numbers)));
    say_number("wrong ", wrong);
    say_number("high ", (u32) (product >> 32));
    say_number("low ", (u32) product);
}

static void strings(void)
{
    static const char text[] = "the end of it";
    u8 *to = &bytes[1];
    const u8 *from = &bytes[5];
    u32 count = 1021;

    for (u32 at = 0; at < sizeof(bytes); at++) {
        bytes[at] = (u8) (at * 7U + (at >> 5));
    }
    /* Down over itself, a byte at a time, from odd to odd. */
    __asm__ volatile("rep movsb" : "+D"(to), "+S"(from), "+c"(count) : : "memory", "cc");
    say_number("up ", checksum(bytes, sizeof(bytes)));
    say_number("left ", count + (u32) (to - bytes));

    to = &bytes[4092];
    from = &bytes[4080];
    count = 500;
    __asm__ volatile("std\n\trep movsl\n\tcld"
                     : "+D"(to), "+S"(from), "+c"(count)
                     :
                     : "memory", "cc");
    say_number("down ", checksum(bytes, sizeof(bytes)));

    to = &bytes[100];
    count = 333;
    __asm__ volatile("rep stosw" : "+D"(to), "+c"(count) : "a"(0x1234) : "memory", "cc");
    to = &bytes[100];
    count = 1000;
    __asm__ volatile("repe scasw" : "+D"(to), "+c"(count) : "a"(0x1234) : "memory", "cc");
    say_number("same ", count);

    to = (u8 *) text;
    count = 0xFFFFFFFFU;
    __asm__ volatile("repne scasb" : "+D"(to), "+c"(count) : "a"(0) : "memory", "cc");
    say_number("length ", ~count - 1U);

    to = bytes;
    from = (const u8 *) text;
    count = sizeof(text);
    __asm__ volatile("rep movsb" : "+D"(to), "+S"(from), "+c"(count) : : "memory", "cc");
    bytes[9] ^= 1;
    to = bytes;
    from = (const u8 *) text;
    count = sizeof(text);
    __asm__ volatile("repe cmpsb" : "+D"(to), "+S"(from), "+c"(count) : : "memory", "cc");
    say_number("differs ", (u32) (from - (const u8 *) text) - 1U);
}

static double squares(u32 terms)
{
    double sum = 0;

    for (u32 at = terms; at != 0; at--) {
        sum += 1.0 / ((double) at * at);
    }

    return sum;
}

static double root(double of)
{
    double guess = of;

    for (int round = 0; round < 40; round++) {
        guess = (guess + of / guess) / 2;
    }

    return guess;
}

static double own_root(double of)
{
    __asm__("fsqrt" : "+t"(of));

    return of;
}

static int nearest(double of)
{
    int answer;

    __asm__("fistpl %0" : "=m"(answer) : "t"(of) : "st");

    return answer;
}

/* A matrix of thirds to its fifth power: many values on the x87's stack at once. */
static double matrix(void)
{
    static double kept[SIDE][SIDE];
    static double power[SIDE][SIDE];
    static double product[SIDE][SIDE];
    double trace = 0;

    for (u32 row = 0; row < SIDE; row++) {
        for (u32 column = 0; column < SIDE; column++) {
            kept[row][column] = ((double) row - (double) column * 2 + 1) / 3;
            power[row][column] = kept[row][column];
        }
    }
    for (int times = 1; times < 5; times++) {
        for (u32 row = 0; row < SIDE; row++) {
            for (u32 column = 0; column < SIDE; column++) {
                double sum = 0;

                for (u32 at = 0; at < SIDE; at++) {
                    sum += power[row][at] * kept[at][column];
                }
                product[row][column] = sum;
            }
        }
        for (u32 row = 0; row < SIDE; row++) {
            for (u32 column = 0; column < SIDE; column++) {
                power[row][column] = product[row][column];
            }
        }
    }
    for (u32 at = 0; at < SIDE; at++) {
        trace += power[at][at];
    }

    return trace;
}

static u32 comparisons(void)
{
    static const double values[] = {-2.5, -0.0, 0.0, 1.0, 1e300};
    u32 bits = 0;

    for (u32 first = 0; first < 5; first++) {
        for (u32 second = 0; second < 5; second++) {
            bits = bits << 1 | (values[first] < values[second]);
        }
    }

    return bits ^ (values[1] == values[2] ? 0x80000000U : 0);
}

/* The x87 is a program's to set, and nothing is on its stack as a line is said. */
static void precision(void)
{
    static const u16 control = 0x027F;

    __asm__ volatile("fninit\n\tfldcw %0" : : "m"(control));
}

static void numbers_with_points(void)
{
    double sum;
    double made;
    double found;
    float narrow;
    int whole;
    u32 compared;

    precision();
    sum = squares(TERMS);
    made = root(2);
    found = own_root(2);
    narrow = (float) (sum * 1000);
    whole = nearest(made * 1000000) - nearest(-2.5) + nearest(3.5);
    compared = comparisons();
    say_double("squares ", sum);
    say_double("root ", made);
    say_double("fsqrt ", found);
    precision();
    say_double("narrow ", narrow);
    say_number("whole ", (u32) whole);
    say_number("compared ", compared);
    precision();
    sum = matrix();
    say_double("matrix ", sum);
}

__attribute__((section(".start"), noreturn)) void start(void)
{
    primes();
    sorting();
    strings();
    numbers_with_points();
    for (;;) {
        ask(0x4C2A, 0, 0);
    }
}
