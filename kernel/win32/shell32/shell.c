/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: these are the entry points a PE32 binary calls, so they keep
 * the Windows names, casing and parameter names the image was compiled against
 * (AVMCCS-S001, ADR-016).
 */

#include "shell32.h"

#include "file.h"
#include "file_path.h"
#include "gui_gateway.h"
#include "kernel32.h"
#include "libk.h"
#include "load_set.h"
#include "process.h"
#include "process_env.h"
#include "registry.h"
#include "user32_internal.h"
#include "user_access.h"
#include "volume.h"

#define SE_ERR_FNF 2U
#define SE_ERR_PNF 3U
#define SE_ERR_OOM 8U
#define SE_ERR_NOASSOC 31U

/* FindExecutableA's answer when it found a program, what Windows 95 gives (Q93FEXE). */
#define FOUND_EXECUTABLE 42U
#define WS_EX_ACCEPTFILES 0x00000010U

/* What a start answers, as WinExec's does: above 32 (PROVISIONAL, B4). */
#define SHELL_STARTED 33U

#define VERB_MAX 32U
#define CLASS_MAX 64U
#define KEY_PATH_MAX 160U
#define COMMAND_MAX PROCESS_COMMAND_LINE_SIZE
#define ERROR_NO_ASSOCIATION 1155U
#define ERROR_BAD_PATHNAME 161U

/* Where Windows 95 keeps HKEY_CLASSES_ROOT: under HKEY_LOCAL_MACHINE. */
#define CLASSES "SOFTWARE\\Classes\\"

static bool copy_in(char *out, size_t size, const char *pointer)
{
    return pointer != NULL && process_user_string(out, size, pointer) == UserAccessOk;
}

/* A REG_SZ default value of a key under HKEY_CLASSES_ROOT, or false. */
static bool class_value(const char *path, char *out, size_t size)
{
    Registry *registry = registry_machine();
    uint32_t key;
    RegistryValueView value;
    bool found = false;

    if (registry_open(registry, REGISTRY_LOCAL_MACHINE, path, false, &key, NULL) != RegistryOk) {
        return false;
    }
    if (registry_query(registry, key, NULL, &value) == RegistryOk &&
        value.type == REGISTRY_TYPE_SZ && value.data_length > 1 && value.data_length <= size) {
        memcpy(out, value.data, value.data_length);
        out[value.data_length - 1] = '\0';
        found = true;
    }
    registry_close(registry, key);

    return found;
}

static bool append(char *out, size_t size, const char *text)
{
    size_t length = strlen(out);
    size_t adding = strlen(text);

    if (length + adding >= size) {
        return false;
    }
    memcpy(out + length, text, adding + 1);

    return true;
}

/*
 * The command a document opens with: its extension's class, then the
 * class's shell\<verb>\command, with %1 standing for the document, or the
 * document after it when the command does not say where (PROVISIONAL).
 */
static uint32_t document_command(const char *verb, const char *extension, const char *document,
                                 char *command)
{
    static char path[KEY_PATH_MAX];
    static char template_text[COMMAND_MAX];
    char class_name[CLASS_MAX];

    path[0] = '\0';
    if (!append(path, sizeof(path), CLASSES) || !append(path, sizeof(path), extension) ||
        !class_value(path, class_name, sizeof(class_name))) {
        return SE_ERR_NOASSOC;
    }
    path[0] = '\0';
    if (!append(path, sizeof(path), CLASSES) || !append(path, sizeof(path), class_name) ||
        !append(path, sizeof(path), "\\shell\\") || !append(path, sizeof(path), verb) ||
        !append(path, sizeof(path), "\\command") ||
        !class_value(path, template_text, sizeof(template_text))) {
        return SE_ERR_NOASSOC;
    }

    command[0] = '\0';
    bool placed = false;

    for (const char *at = template_text; *at != '\0'; at++) {
        char one[2] = {*at, '\0'};

        if (at[0] == '%' && at[1] == '1') {
            if (!append(command, COMMAND_MAX, document)) {
                return SE_ERR_OOM;
            }
            placed = true;
            at++;
        } else if (!append(command, COMMAND_MAX, one)) {
            return SE_ERR_OOM;
        }
    }
    if (!placed &&
        (!append(command, COMMAND_MAX, " ") || !append(command, COMMAND_MAX, document))) {
        return SE_ERR_OOM;
    }

    return 0;
}

/* The program a command starts: its first word, or what its opening quotes hold. */
static void command_program(const char *command, char *out, size_t size)
{
    size_t length = 0;
    char end = ' ';

    if (*command == '"') {
        end = '"';
        command++;
    }
    while (command[length] != '\0' && command[length] != end && length + 1 < size) {
        out[length] = command[length];
        length++;
    }
    out[length] = '\0';
}

/* The extensions whose files run themselves rather than open with a class's command. */
static bool runs_itself(const char *extension)
{
    static const char *const programs[] = {".EXE", ".COM", ".BAT", ".PIF"};

    for (uint32_t index = 0; index < sizeof(programs) / sizeof(programs[0]); index++) {
        if (libk_strcasecmp(extension, programs[index]) == 0) {
            return true;
        }
    }

    return false;
}

/* The program extensions, in the order Windows 95's shell tries them (Q98REG's fx lines). */
static const char *const program_extensions[] = {".pif", ".com", ".exe", ".bat"};

/* What PATH may hold that the search reads; a longer one is read no further. */
#define SEARCH_PATH_MAX 512U

/*
 * One call's texts. A look at a drive waits, and another thread's call may run
 * meanwhile, so they are never static, as what is read of the registry may be.
 */
typedef struct
{
    char file[FILE_PATH_MAX];
    char parameters[COMMAND_MAX];
    char directory[FILE_PATH_MAX];
    /* What the file names: its full path, and the program it is or opens with. */
    char full[FILE_PATH_MAX];
    char program[FILE_PATH_MAX];
    char command[COMMAND_MAX];
    /* A path's other forms, for whoever makes one. */
    char joined[FILE_PATH_MAX];
    char long_form[FILE_PATH_MAX];
    /* The search for a program: PATH and its entry, a name in a folder, and each try's two. */
    char path[SEARCH_PATH_MAX];
    char entry[FILE_PATH_MAX];
    char base[FILE_PATH_MAX];
    char candidate[FILE_PATH_MAX];
    char tried[FILE_PATH_MAX];
} ShellTexts;

/*
 * They lie in an empty set of a start's files, which the thread gives back
 * should it end while it waits. NULL when there is no memory.
 */
static ShellTexts *take_texts(LoadSet **set)
{
    void *room = NULL;

    return load_set_begin(set, sizeof(ShellTexts), &room) == ERROR_SUCCESS ? room : NULL;
}

/*
 * @p base with each program extension added in turn, the first that is a
 * file; @p missed counts the tries that found nothing.
 */
static bool program_at(ShellTexts *texts, const char *base, char *result, uint32_t *missed)
{
    char *candidate = texts->candidate;
    int32_t part;

    for (uint32_t index = 0; index < sizeof(program_extensions) / sizeof(program_extensions[0]);
         index++) {
        uint32_t attributes = 0;

        candidate[0] = '\0';
        if (!append(candidate, FILE_PATH_MAX, base) ||
            !append(candidate, FILE_PATH_MAX, program_extensions[index])) {
            return false;
        }
        if (process_path_full(candidate, texts->tried, &part) == FilePathOk &&
            volume_exists((uint8_t) texts->tried[0]) &&
            kernel32_served_attributes(texts->tried, &attributes) == ERROR_SUCCESS &&
            (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
            result[0] = '\0';
            (void) append(result, FILE_PATH_MAX, candidate);
            return true;
        }
        (*missed)++;
    }

    return false;
}

/* @p name in @p folder, or the folder's own name for an empty one, as a program. */
static bool program_in(ShellTexts *texts, const char *folder, const char *name, char *result,
                       uint32_t *missed)
{
    char *base = texts->base;
    size_t length = strlen(folder);

    base[0] = '\0';
    if (!append(base, FILE_PATH_MAX, folder)) {
        return false;
    }
    if (name[0] != '\0' &&
        ((length != 0 && folder[length - 1] != '\\' && !append(base, FILE_PATH_MAX, "\\")) ||
         !append(base, FILE_PATH_MAX, name))) {
        return false;
    }

    return program_at(texts, base, result, missed);
}

/* @p name as a program in each of @p folders, then in each folder PATH names, in its order. */
static bool search_program(ShellTexts *texts, const char *const *folders, uint32_t count,
                           const char *name, char *result, uint32_t *missed)
{
    for (uint32_t index = 0; index < count; index++) {
        if (program_in(texts, folders[index], name, result, missed)) {
            return true;
        }
    }
    if (!kernel32_environment_value("PATH", texts->path, sizeof(texts->path))) {
        return false;
    }
    for (const char *at = texts->path; *at != '\0';) {
        size_t length = 0;

        while (at[length] != '\0' && at[length] != ';') {
            length++;
        }
        if (length != 0 && length < sizeof(texts->entry)) {
            memcpy(texts->entry, at, length);
            texts->entry[length] = '\0';
            if (program_in(texts, texts->entry, name, result, missed)) {
                return true;
            }
        }
        at += length;
        if (*at == ';') {
            at++;
        }
    }

    return false;
}

/*
 * FindExecutableA("") names a folder's own program (Q98REG's fx lines): the
 * folder lpDirectory names when it is given, else the current one, then each
 * PATH entry, each tried with the program extensions added to its own name,
 * so C:\WINDOWS\COMMAND on the path gives C:\WINDOWS\COMMAND.com. With none
 * of them, the program the Folder class opens folders with. The last error is
 * what the search leaves: 161, the empty name's own, when the first try finds
 * a program; 2 after a try that missed; 126 after the Folder class
 * (PROVISIONAL: why 126).
 */
static uint32_t find_for_empty(ShellTexts *texts, const char *directory, char *result)
{
    char *folder = texts->full;
    static char path[KEY_PATH_MAX];
    static char template_text[COMMAND_MAX];
    uint32_t missed = 0;

    folder[0] = '\0';
    if (!append(folder, FILE_PATH_MAX,
                directory[0] != '\0' ? directory : process_current_directory())) {
        thread_set_last_error(ERROR_FILE_NOT_FOUND);
        return SE_ERR_FNF;
    }
    const char *const folders[] = {folder};

    if (search_program(texts, folders, 1, "", result, &missed)) {
        thread_set_last_error(missed == 0 ? ERROR_BAD_PATHNAME : ERROR_FILE_NOT_FOUND);
        return FOUND_EXECUTABLE;
    }
    path[0] = '\0';
    if (!append(path, sizeof(path), CLASSES) ||
        !append(path, sizeof(path), "Folder\\shell\\open\\command") ||
        !class_value(path, template_text, sizeof(template_text))) {
        result[0] = '\0';
        thread_set_last_error(ERROR_FILE_NOT_FOUND);
        return SE_ERR_NOASSOC;
    }
    command_program(template_text, result, FILE_PATH_MAX);
    thread_set_last_error(ERROR_MOD_NOT_FOUND);

    return FOUND_EXECUTABLE;
}

/*
 * Q93FEXE: the name, found in lpDirectory when one is given and in the
 * current folder otherwise, must be there: 2 with the error 2 when it or its
 * folder is not, 3 for a folder on its way. A program answers 42 with its own
 * path in short form; a document 42 with the program its class's open command
 * starts, as the registry spells it, and the last error 0; a name with no
 * extension 31 with the error 2, and one no class takes 31. The result is
 * emptied for any answer but 42. An empty name is the folder's own
 * (find_for_empty).
 */
static uint32_t find_executable(ShellTexts *texts)
{
    const char *file = texts->file;
    const char *directory = texts->directory;
    char *result = texts->program;
    char *full = texts->full;
    char *joined = texts->joined;
    static char path[KEY_PATH_MAX];
    static char template_text[COMMAND_MAX];
    char class_name[CLASS_MAX];
    const char *extension = NULL;
    uint32_t attributes = 0;
    int32_t part;

    result[0] = '\0';
    if (file[0] == '\0') {
        return find_for_empty(texts, directory, result);
    }
    joined[0] = '\0';
    if (directory[0] != '\0' && !(file[0] != '\0' && (file[1] == ':' || file[0] == '\\'))) {
        if (!append(joined, FILE_PATH_MAX, directory) ||
            (directory[strlen(directory) - 1] != '\\' && !append(joined, FILE_PATH_MAX, "\\"))) {
            thread_set_last_error(ERROR_FILE_NOT_FOUND);
            return SE_ERR_FNF;
        }
    }
    if (!append(joined, FILE_PATH_MAX, file) ||
        process_path_full(joined, full, &part) != FilePathOk) {
        thread_set_last_error(ERROR_FILE_NOT_FOUND);
        return SE_ERR_FNF;
    }

    DWORD error = volume_exists((uint8_t) full[0]) ? kernel32_served_attributes(full, &attributes)
                                                   : ERROR_FILE_NOT_FOUND;

    if (error == ERROR_PATH_NOT_FOUND && directory[0] != '\0' &&
        process_path_full(directory, texts->long_form, &part) == FilePathOk &&
        kernel32_served_attributes(texts->long_form, &attributes) != ERROR_SUCCESS) {
        error = ERROR_FILE_NOT_FOUND;
    }
    if (error != ERROR_SUCCESS) {
        thread_set_last_error(error == ERROR_PATH_NOT_FOUND ? ERROR_PATH_NOT_FOUND
                                                            : ERROR_FILE_NOT_FOUND);
        return SE_ERR_FNF;
    }
    for (const char *at = full; *at != '\0'; at++) {
        if (*at == '.') {
            extension = at;
        } else if (*at == '\\') {
            extension = NULL;
        }
    }
    if (extension == NULL) {
        thread_set_last_error(ERROR_FILE_NOT_FOUND);
        return SE_ERR_NOASSOC;
    }
    if (runs_itself(extension)) {
        return kernel32_path_forms(full, texts->long_form, result) == ERROR_SUCCESS
                   ? FOUND_EXECUTABLE
                   : SE_ERR_FNF;
    }
    path[0] = '\0';
    if (!append(path, sizeof(path), CLASSES) || !append(path, sizeof(path), extension) ||
        !class_value(path, class_name, sizeof(class_name))) {
        return SE_ERR_NOASSOC;
    }
    path[0] = '\0';
    if (!append(path, sizeof(path), CLASSES) || !append(path, sizeof(path), class_name) ||
        !append(path, sizeof(path), "\\shell\\open\\command") ||
        !class_value(path, template_text, sizeof(template_text))) {
        return SE_ERR_NOASSOC;
    }
    command_program(template_text, result, FILE_PATH_MAX);
    thread_set_last_error(ERROR_SUCCESS);

    return FOUND_EXECUTABLE;
}

DWORD WINAPI sh32_FindExecutableA(const char *lpFile, const char *lpDirectory, char *lpResult)
{
    LoadSet *set;
    ShellTexts *texts = take_texts(&set);
    uint32_t answer = SE_ERR_FNF;

    if (texts == NULL) {
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);
        return SE_ERR_OOM;
    }
    if (!copy_in(texts->file, sizeof(texts->file), lpFile) ||
        (lpDirectory != NULL &&
         !copy_in(texts->directory, sizeof(texts->directory), lpDirectory))) {
        thread_set_last_error(ERROR_FILE_NOT_FOUND);
    } else {
        answer = find_executable(texts);
        if (!process_copy_out(lpResult, texts->program, (uint32_t) strlen(texts->program) + 1)) {
            answer = SE_ERR_FNF;
        }
    }
    load_set_end(set);

    return answer;
}

static uint32_t answer_of(DWORD error)
{
    switch (error) {
    case ERROR_SUCCESS:
        return SHELL_STARTED;
    case ERROR_FILE_NOT_FOUND:
        return SE_ERR_FNF;
    case ERROR_PATH_NOT_FOUND:
    case ERROR_DIRECTORY:
        return SE_ERR_PNF;
    default:
        return SE_ERR_OOM;
    }
}

/* What WM_COPYDATA carries between processes, less the show command before the path. */
#define FOLDER_PATH_MAX 240U

/*
 * A folder, or a drive's root, is the shell's to open (ADR-228): it answers at
 * once and the window comes afterwards, as Explorer's did (SV4:5-117,
 * SV5:6-23). The path goes made full, or in its 8.3 form when that is too
 * long to carry; true when a shell took it.
 */
static bool open_folder(ShellTexts *texts, uint32_t show)
{
    struct
    {
        uint32_t show;
        char path[FOLDER_PATH_MAX];
    } request;
    const char *path = texts->full;

    if (strlen(path) >= FOLDER_PATH_MAX) {
        if (kernel32_path_forms(texts->full, texts->long_form, texts->joined) != ERROR_SUCCESS ||
            strlen(texts->joined) >= FOLDER_PATH_MAX) {
            return false;
        }
        path = texts->joined;
    }
    request.show = show;
    memcpy(request.path, path, strlen(path) + 1);

    return shell32_tell_shell(SHELL32_SHELL_OPEN_FOLDER, &request,
                              (uint32_t) (sizeof(request.show) + strlen(path) + 1));
}

/* A served folder, or a drive's root, by its full path. */
static bool is_folder(const char *full)
{
    uint32_t attributes = 0;

    return volume_exists((uint8_t) full[0]) &&
           kernel32_served_attributes(full, &attributes) == ERROR_SUCCESS &&
           (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

/*
 * A program, an .EXE, a .COM, a batch file or a PIF, is started with its
 * parameters (k32_start_program), the last three in the DOS host (ADR-269,
 * ADR-328, ADR-329); any other file is opened with the command the
 * registry names for its extension's class and the verb, "open" when none
 * is given, the document in the place of %1, the parameters dropped
 * (ADR-190; Q79SHEX doc, doc_params). A document must be there when its
 * drive is served. Q79SHEX's answers: above 32 for a start, SE_ERR_FNF for
 * a program or document that is not there, below a directory that is not
 * there too (missing_dir), SE_ERR_NOASSOC for a file no class takes and a
 * verb its class lacks (noclass, noverb).
 */
/*
 * A program named with no extension, the program extensions added in their
 * order: a name with a folder in that folder alone; a bare name in
 * lpDirectory or else the current folder, then the system and Windows
 * folders and PATH's, where CreateProcessA looks for a bare name
 * (73:4-27). PROVISIONAL: ShellExecuteA's own search was not measured, only
 * FindExecutableA's extensions (Q98REG), that Windows 95's Run starts
 * "regedit", and that a bare name it cannot find fails as a missing program
 * does (97R).
 */
static bool shell_program(ShellTexts *texts)
{
    const char *name = texts->file;
    const char *const folders[] = {texts->directory[0] != '\0' ? texts->directory
                                                               : process_current_directory(),
                                   K32_SYSTEM_DIRECTORY, K32_WINDOWS_DIRECTORY};
    uint32_t missed = 0;

    for (const char *at = name; *at != '\0'; at++) {
        if (*at == '\\' || *at == '/' || *at == ':') {
            return program_at(texts, name, texts->program, &missed);
        }
    }

    return search_program(texts, folders, sizeof(folders) / sizeof(folders[0]), name,
                          texts->program, &missed);
}

/* A bare @p name with .EXE added, as App Paths keys its programs; false for one with a folder. */
static bool app_paths_name(const char *name, char *out)
{
    size_t length = strlen(name);

    for (const char *at = name; *at != '\0'; at++) {
        if (*at == '\\' || *at == '/' || *at == ':') {
            return false;
        }
    }
    if (length + 5U > FILE_PATH_MAX) {
        return false;
    }
    memcpy(out, name, length);
    memcpy(out + length, ".EXE", 5);

    return true;
}

static uint32_t execute(ShellTexts *texts, const char *verb, uint32_t show)
{
    const char *file = texts->file;
    const char *parameters = texts->parameters;
    const char *directory = texts->directory;
    char *full = texts->full;
    const char *extension = NULL;
    int32_t part;

    if (file[0] == '\0') {
        return SE_ERR_FNF;
    }

    /*
     * Windows 95's answer for a folder, 7207 every time, is no start's; ours
     * is a start's (PROVISIONAL). With no shell, or one that does not take it,
     * a folder is answered as before (PROVISIONAL: Windows 95 starts its
     * Explorer.exe then).
     */
    if (libk_strcasecmp(verb, "open") == 0 && process_path_full(file, full, &part) == FilePathOk &&
        is_folder(full) && open_folder(texts, show)) {
        return SHELL_STARTED;
    }

    for (const char *at = file; *at != '\0'; at++) {
        if (*at == '.') {
            extension = at;
        } else if (*at == '\\' || *at == '/' || *at == ':') {
            extension = NULL;
        }
    }

    if (extension != NULL && runs_itself(extension)) {
        if (libk_strcasecmp(verb, "open") != 0) {
            return SE_ERR_NOASSOC;
        }
        return answer_of(k32_start_program(file, parameters, directory, (UINT) show));
    }

    uint32_t attributes = 0;

    if (extension == NULL) {
        /* A file of that very name is a document no class takes, as before. */
        if (process_path_full(file, full, &part) == FilePathOk &&
            volume_exists((uint8_t) full[0]) &&
            kernel32_served_attributes(full, &attributes) == ERROR_SUCCESS) {
            return SE_ERR_NOASSOC;
        }
        if (!shell_program(texts)) {
            /*
             * A bare name its search cannot find is a program App Paths
             * names, with .EXE added, as Windows 95's Run starts "wordpad"
             * (PROVISIONAL); k32_start_program reads App Paths itself.
             */
            if (!app_paths_name(file, texts->program) || !k32_app_paths_known(texts->program)) {
                return SE_ERR_FNF;
            }
        }
        if (libk_strcasecmp(verb, "open") != 0) {
            return SE_ERR_NOASSOC;
        }
        return answer_of(k32_start_program(texts->program, parameters, directory, (UINT) show));
    }
    if (process_path_full(file, full, &part) != FilePathOk) {
        return SE_ERR_NOASSOC;
    }

    if (volume_exists((uint8_t) full[0]) &&
        kernel32_served_attributes(full, &attributes) != ERROR_SUCCESS) {
        return SE_ERR_FNF;
    }

    uint32_t refused = document_command(verb, extension, full, texts->command);

    if (refused != 0) {
        return refused;
    }

    return answer_of(k32_start_command(texts->command, directory, (UINT) show));
}

uint32_t shell32_execute(const char *verb, const char *file, const char *parameters,
                         const char *directory, uint32_t show)
{
    LoadSet *set;
    ShellTexts *texts = take_texts(&set);
    uint32_t answer = SE_ERR_OOM;

    if (texts == NULL) {
        return answer;
    }
    if (append(texts->file, sizeof(texts->file), file) &&
        append(texts->parameters, sizeof(texts->parameters), parameters) &&
        append(texts->directory, sizeof(texts->directory), directory)) {
        answer = execute(texts, verb, show);
    }
    load_set_end(set);

    return answer;
}

/*
 * Q79SHEX: the answer, and the last error that says the same, 0 after a
 * start; the Run box, which asks shell32_execute itself, leaves it alone.
 * PROVISIONAL: SE_ERR_PNF's and SE_ERR_OOM's.
 */
static DWORD answered(uint32_t answer)
{
    switch (answer) {
    case SE_ERR_FNF:
        thread_set_last_error(ERROR_FILE_NOT_FOUND);
        break;
    case SE_ERR_PNF:
        thread_set_last_error(ERROR_PATH_NOT_FOUND);
        break;
    case SE_ERR_NOASSOC:
        thread_set_last_error(ERROR_NO_ASSOCIATION);
        break;
    case SE_ERR_OOM:
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);
        break;
    default:
        thread_set_last_error(ERROR_SUCCESS);
        break;
    }

    return answer;
}

DWORD WINAPI sh32_ShellExecuteA(DWORD hwnd, const char *lpOperation, const char *lpFile,
                                const char *lpParameters, const char *lpDirectory, LONG nShowCmd)
{
    char verb[VERB_MAX] = "open";
    LoadSet *set;
    ShellTexts *texts = take_texts(&set);
    uint32_t answer = SE_ERR_FNF;

    (void) hwnd;

    if (texts == NULL) {
        return answered(SE_ERR_OOM);
    }
    if (copy_in(texts->file, sizeof(texts->file), lpFile) && texts->file[0] != '\0') {
        if (lpOperation != NULL && !copy_in(verb, sizeof(verb), lpOperation)) {
            answer = SE_ERR_NOASSOC;
        } else if ((lpParameters == NULL ||
                    copy_in(texts->parameters, sizeof(texts->parameters), lpParameters)) &&
                   (lpDirectory == NULL ||
                    copy_in(texts->directory, sizeof(texts->directory), lpDirectory))) {
            answer = execute(texts, verb, (uint32_t) nShowCmd);
        }
    }
    load_set_end(set);

    return answered(answer);
}

/*
 * The window says it takes dropped files, as Windows marks it, though nothing
 * can be dragged onto it yet. Only the caller's own windows are marked.
 */
void WINAPI sh32_DragAcceptFiles(DWORD hWnd, BOOL fAccept)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpWindowLong);

    GuiWindow *window = user32_window(hWnd);

    if (window != NULL && window->owner_pid == call.context.pid) {
        if (fAccept) {
            window->ex_style |= WS_EX_ACCEPTFILES;
        } else {
            window->ex_style &= ~WS_EX_ACCEPTFILES;
        }
    }

    gui_gateway_leave(&call);
}

/*
 * A drop is a DROPFILES block in the program's global memory: the names from
 * pFiles on, each with its NUL, the list ending in an empty one. A pFiles
 * whose low word is 8 is Windows 3.1's layout, a WORD point and a WORD fNC
 * before the names; fWide is never read, so a wide list reads as one-letter
 * names (Q98REG's dq lines).
 */
#define DROP_OLD_LAYOUT 8U

typedef struct
{
    uint32_t base;
    uint32_t size;
    uint32_t names;
} DropBlock;

/* The block locked, whatever it is (PROVISIONAL). */
static bool drop_open(uint32_t handle, DropBlock *drop)
{
    GlobalMemory *global = process_global_memory();
    uint32_t files;

    if (global == NULL || global_lock(global, handle, &drop->base) != GlobalOk || drop->base == 0) {
        return false;
    }
    if (global_size(global, handle, &drop->size) != GlobalOk ||
        !process_copy_in(&files, (const void *) (uintptr_t) drop->base, sizeof(files))) {
        drop->size = 0;
        files = 0;
    }
    drop->names = (files & 0xFFFFU) == DROP_OLD_LAYOUT ? DROP_OLD_LAYOUT : files;

    return true;
}

static void drop_close(uint32_t handle)
{
    GlobalMemory *global = process_global_memory();
    bool locked;

    if (global != NULL) {
        (void) global_unlock(global, handle, &locked);
    }
}

/* The length of the name at @p at; false past the block or without its NUL there. */
static bool drop_name(const DropBlock *drop, uint32_t at, uint32_t *length_out)
{
    char chunk[32];

    for (uint32_t length = 0; at < drop->size && length < drop->size - at;) {
        uint32_t want = drop->size - at - length;

        if (want > sizeof(chunk)) {
            want = sizeof(chunk);
        }
        if (!process_copy_in(chunk, (const void *) (uintptr_t) (drop->base + at + length), want)) {
            return false;
        }
        for (uint32_t index = 0; index < want; index++) {
            if (chunk[index] == '\0') {
                *length_out = length + index;
                return true;
            }
        }
        length += want;
    }

    return false;
}

/* Copy @p length bytes of the name at @p at, cut to @p cch with its NUL, as the program asked. */
static void drop_copy(const DropBlock *drop, uint32_t at, uint32_t length, char *buffer, UINT cch)
{
    char chunk[32];
    uint32_t copied = 0;

    if (cch == 0) {
        return;
    }
    if (length > cch - 1U) {
        length = cch - 1U;
    }
    while (copied < length) {
        uint32_t piece = length - copied < sizeof(chunk) ? length - copied : sizeof(chunk);

        if (!process_copy_in(chunk, (const void *) (uintptr_t) (drop->base + at + copied), piece) ||
            !process_copy_out(buffer + copied, chunk, piece)) {
            return;
        }
        copied += piece;
    }
    (void) process_copy_out(buffer + copied, "", 1);
}

/*
 * The count for 0xFFFFFFFF; a name's whole length without its NUL, copied
 * as far as cch allows when there is a buffer; 0 past the last name.
 */
UINT WINAPI sh32_DragQueryFileA(DWORD hDrop, UINT iFile, char *lpszFile, UINT cch)
{
    DropBlock drop;
    uint32_t at;
    uint32_t length;
    UINT index = 0;
    UINT answer = 0;

    if (!drop_open(hDrop, &drop)) {
        return 0;
    }
    for (at = drop.names; drop_name(&drop, at, &length) && length != 0; at += length + 1U) {
        if (index == iFile) {
            if (lpszFile != NULL) {
                drop_copy(&drop, at, length, lpszFile, cch);
            }
            answer = length;
            break;
        }
        index++;
    }
    if (iFile == 0xFFFFFFFFU) {
        answer = index;
    }
    drop_close(hDrop);

    return answer;
}

/* Where the drop was let go, as stored, and whether in the client area (not fNC). */
BOOL WINAPI sh32_DragQueryPoint(DWORD hDrop, void *lppt)
{
    DropBlock drop;
    uint8_t header[16] = {0};
    POINT point;
    uint32_t outside;

    if (!drop_open(hDrop, &drop)) {
        return FALSE;
    }
    (void) process_copy_in(header, (const void *) (uintptr_t) drop.base,
                           drop.size < sizeof(header) ? drop.size : sizeof(header));
    drop_close(hDrop);
    if (drop.names == DROP_OLD_LAYOUT) {
        point.x = (int16_t) (header[2] | (header[3] << 8));
        point.y = (int16_t) (header[4] | (header[5] << 8));
        outside = (uint32_t) header[6] | ((uint32_t) header[7] << 8);
    } else {
        memcpy(&point.x, header + 4, sizeof(point.x));
        memcpy(&point.y, header + 8, sizeof(point.y));
        memcpy(&outside, header + 12, sizeof(outside));
    }
    (void) process_copy_out(lppt, &point, sizeof(point));

    return outside == 0 ? TRUE : FALSE;
}

/* The block that carried the names is freed. */
void WINAPI sh32_DragFinish(DWORD hDrop)
{
    (void) k32_GlobalFree(hDrop);
}
