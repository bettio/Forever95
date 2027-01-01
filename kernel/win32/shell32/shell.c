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
#include "link_read.h"
#include "load_set.h"
#include "process.h"
#include "process_env.h"
#include "registry.h"
#include "user32_internal.h"
#include "user_access.h"
#include "volume.h"

#define SE_ERR_FNF 2U
#define SE_ERR_ACCESSDENIED 5U
#define SE_ERR_OOM 8U
#define SE_ERR_SHARE 26U
#define SE_ERR_NOASSOC 31U
#define SE_ERR_DLLNOTFOUND 32U

/* FindExecutableA's answer when it found a program, what Windows 95 gives (Q93FEXE). */
#define FOUND_EXECUTABLE 42U
#define WS_EX_ACCEPTFILES 0x00000010U

/*
 * What a program that started answers. Windows 95 gives its instance handle
 * when it knows one already, and 42 otherwise, as nearly every time it was
 * asked (Q79SHEX, Q113EXEC).
 */
#define PROGRAM_STARTED 42U

/*
 * What a folder opened answers: the instance handle of the shell that shows
 * it, which was this one each time Explorer was asked (SHOTSW), and the last
 * error the asking leaves (Q113EXPL).
 */
#define FOLDER_OPENED 7207U
#define FOLDER_OPENED_ERROR ERROR_OUTOFMEMORY

/* The folder a call that names no file opens (Q113EXEC null_file, empty_file). */
#define NO_FILE_FOLDER "C:\\"

#define VERB_MAX SHELL32_VERB_MAX
#define CLASS_MAX SHELL32_CLASS_MAX
#define KEY_PATH_MAX 160U
#define COMMAND_MAX PROCESS_COMMAND_LINE_SIZE
#define ERROR_NO_NETWORK 1222U
#define ERROR_OUTOFMEMORY 14U

/* Where Windows 95 keeps HKEY_CLASSES_ROOT: under HKEY_LOCAL_MACHINE. */
#define CLASSES "SOFTWARE\\Classes\\"

static bool copy_in(char *out, size_t size, const char *pointer)
{
    return pointer != NULL && process_user_string(out, size, pointer) == UserAccessOk;
}

/* The REG_SZ default value of the key @p path names under @p root, or false. */
static bool key_value(uint32_t root, const char *path, char *out, size_t size)
{
    Registry *registry = registry_machine();
    uint32_t key;
    RegistryValueView value;
    bool found = false;

    if (registry_open(registry, root, path, false, &key, NULL) != RegistryOk) {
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

static bool class_value(const char *path, char *out, size_t size)
{
    return key_value(REGISTRY_LOCAL_MACHINE, path, out, size);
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
 * Where the class that opens a file has its keys, under the root the answer
 * is: the class a program chose, by its name or by a key it has open, or the
 * extension's. 0 when there is none.
 */
static uint32_t class_keys(const ShellExecution *how, const char *extension, char *path,
                           size_t size)
{
    char class_name[CLASS_MAX];

    path[0] = '\0';
    if (how->class_key != 0) {
        return how->class_key;
    }
    if (how->class_name != NULL) {
        /* A CLSID stands for its own key (PROVISIONAL). */
        return append(path, size, CLASSES) &&
                       (how->class_name[0] != '{' || append(path, size, "CLSID\\")) &&
                       append(path, size, how->class_name) && append(path, size, "\\")
                   ? REGISTRY_LOCAL_MACHINE
                   : 0;
    }
    if (!append(path, size, CLASSES) || !append(path, size, extension) ||
        !class_value(path, class_name, sizeof(class_name))) {
        return 0;
    }
    path[0] = '\0';

    return append(path, size, CLASSES) && append(path, size, class_name) && append(path, size, "\\")
               ? REGISTRY_LOCAL_MACHINE
               : 0;
}

/*
 * The class's own first verb, for a call that names none: what its shell key
 * says, up to a comma, else "open" (PROVISIONAL: as Windows documents it).
 */
static void first_verb(uint32_t root, const char *class_path, char verb[VERB_MAX])
{
    static char path[KEY_PATH_MAX];
    size_t length = 0;

    path[0] = '\0';
    if (append(path, sizeof(path), class_path) && append(path, sizeof(path), "shell") &&
        key_value(root, path, verb, VERB_MAX)) {
        while (verb[length] != '\0' && verb[length] != ',' && verb[length] != ' ') {
            length++;
        }
    }
    verb[length] = '\0';
    if (length == 0) {
        memcpy(verb, "open", sizeof("open"));
    }
}

/*
 * The command a document opens with: its class's shell\<verb>\command, with
 * %1 standing for the document, or the document after it when the command
 * does not say where (PROVISIONAL).
 */
static DWORD document_command(const ShellExecution *how, const char *extension,
                              const char *document, char *command)
{
    static char class_path[KEY_PATH_MAX];
    static char path[KEY_PATH_MAX];
    static char template_text[COMMAND_MAX];
    char verb[VERB_MAX];
    uint32_t root = class_keys(how, extension, class_path, sizeof(class_path));

    if (root == 0) {
        return ERROR_NO_ASSOCIATION;
    }
    if (how->verb == NULL) {
        first_verb(root, class_path, verb);
    }
    path[0] = '\0';
    if (!append(path, sizeof(path), class_path) || !append(path, sizeof(path), "shell\\") ||
        !append(path, sizeof(path), how->verb != NULL ? how->verb : verb) ||
        !append(path, sizeof(path), "\\command") ||
        !key_value(root, path, template_text, sizeof(template_text))) {
        return ERROR_NO_ASSOCIATION;
    }

    command[0] = '\0';
    bool placed = false;

    for (const char *at = template_text; *at != '\0'; at++) {
        char one[2] = {*at, '\0'};

        if (at[0] == '%' && at[1] == '1') {
            if (!append(command, COMMAND_MAX, document)) {
                return ERROR_NOT_ENOUGH_MEMORY;
            }
            placed = true;
            at++;
        } else if (!append(command, COMMAND_MAX, one)) {
            return ERROR_NOT_ENOUGH_MEMORY;
        }
    }
    if (!placed &&
        (!append(command, COMMAND_MAX, " ") || !append(command, COMMAND_MAX, document))) {
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    return ERROR_SUCCESS;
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
    /* What a shortcut says of its target. */
    ShellLink link;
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
    if (!append(joined, FILE_PATH_MAX, file)) {
        thread_set_last_error(ERROR_FILE_NOT_FOUND);
        return SE_ERR_FNF;
    }

    file_path_error_t made = process_path_full(joined, full, &part);

    if (made != FilePathOk) {
        thread_set_last_error(made == FilePathBad      ? ERROR_BAD_PATHNAME
                              : made == FilePathRemote ? ERROR_ACCESS_DENIED
                                                       : ERROR_FILE_NOT_FOUND);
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

/* What a failure answers for its error (PROVISIONAL). */
ShellExecuted shell32_failed(DWORD error)
{
    ShellExecuted executed = {.instance = SE_ERR_ACCESSDENIED, .error = error};

    switch (error) {
    case ERROR_OUTOFMEMORY:
        executed.instance = SE_ERR_OOM;
        break;
    case ERROR_SHARING_VIOLATION:
        executed.instance = SE_ERR_SHARE;
        break;
    case ERROR_NO_ASSOCIATION:
        executed.instance = SE_ERR_NOASSOC;
        break;
    case ERROR_DLL_NOT_FOUND:
        executed.instance = SE_ERR_DLLNOTFOUND;
        break;
    default:
        if (error < SE_ERR_SHARE) {
            executed.instance = error;
        }
        break;
    }

    return executed;
}

static ShellExecuted started(DWORD error)
{
    const ShellExecuted program = {.instance = PROGRAM_STARTED, .error = ERROR_SUCCESS};

    return error == ERROR_SUCCESS ? program : shell32_failed(error);
}

ShellExecuted shell32_folder_opened(void)
{
    return (ShellExecuted) {.instance = FOLDER_OPENED, .error = FOLDER_OPENED_ERROR};
}

/* What WM_COPYDATA carries between processes, less the show command before the path. */
#define FOLDER_PATH_MAX 240U

/*
 * A folder is the shell's to open (ADR-228): it answers at once and the
 * window comes afterwards, as Explorer's did (SV4:5-117, SV5:6-23). True when
 * a shell took it.
 */
static bool tell_open(const char *folder, uint32_t show)
{
    struct
    {
        uint32_t show;
        char path[FOLDER_PATH_MAX];
    } request;
    uint32_t size = (uint32_t) strlen(folder) + 1;

    if (size > sizeof(request.path)) {
        return false;
    }
    request.show = show;
    memcpy(request.path, folder, size);

    return shell32_tell_shell(SHELL32_SHELL_OPEN_FOLDER, &request,
                              (uint32_t) sizeof(request.show) + size);
}

/* The folder's full path goes to the shell, or its 8.3 form when that is too long to carry. */
static bool open_folder(ShellTexts *texts, uint32_t show)
{
    if (strlen(texts->full) < FOLDER_PATH_MAX) {
        return tell_open(texts->full, show);
    }

    return kernel32_path_forms(texts->full, texts->long_form, texts->joined) == ERROR_SUCCESS &&
           tell_open(texts->joined, show);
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

/*
 * The verbs folders have. One to explore opens as one to open does (STAND-IN
 * until the shell has the two-pane Explorer).
 */
static bool is_folder_verb(const char *verb)
{
    return verb == NULL || libk_strcasecmp(verb, "open") == 0 ||
           libk_strcasecmp(verb, "explore") == 0;
}

/*
 * With no shell, or one that does not take it, a folder is a file no class
 * takes (PROVISIONAL: Windows 95 starts its Explorer.exe then).
 */
ShellExecuted shell32_open_place(const char *place, const ShellExecution *how)
{
    return is_folder_verb(how->verb) && tell_open(place, how->show)
               ? shell32_folder_opened()
               : shell32_failed(ERROR_NO_ASSOCIATION);
}

/* @p document opened with its class's command: @p extension's, when the caller names none. */
static ShellExecuted open_document(ShellTexts *texts, const ShellExecution *how,
                                   const char *extension, const char *document)
{
    DWORD error = document_command(how, extension, document, texts->command);

    return error != ERROR_SUCCESS ? shell32_failed(error)
                                  : started(k32_start_command(texts->command, texts->directory,
                                                              (UINT) how->show, how->process));
}

static ShellExecuted execute(ShellTexts *texts, const ShellExecution *how, bool by_shortcut);

/*
 * What a shortcut names is opened in its place: in the shortcut's folder and
 * with its arguments, the caller's after them, and its window as the shortcut
 * has it unless the caller asks for more than a normal one. PROVISIONAL: no
 * run opened a shortcut through ShellExecuteA. One that names another
 * shortcut, or cannot be read, is a file no class takes.
 */
static ShellExecuted open_shortcut(ShellTexts *texts, const ShellExecution *how)
{
    ShellExecution target = *how;
    ShellLink *link = &texts->link;
    ExtractRead read;

    shell32_extract_read(texts->full, &read);

    bool understood = read.bytes != NULL && link_read(read.bytes, read.size, link);

    shell32_extract_done(&read);
    if (!understood || link->target[0] == '\0') {
        return shell32_failed(ERROR_NO_ASSOCIATION);
    }
    if (link->arguments[0] != '\0') {
        texts->command[0] = '\0';
        if (!append(texts->command, sizeof(texts->command), link->arguments) ||
            (texts->parameters[0] != '\0' &&
             (!append(texts->command, sizeof(texts->command), " ") ||
              !append(texts->command, sizeof(texts->command), texts->parameters)))) {
            return shell32_failed(ERROR_NOT_ENOUGH_MEMORY);
        }
        memcpy(texts->parameters, texts->command, strlen(texts->command) + 1);
    }
    if (link->working_directory[0] != '\0') {
        memcpy(texts->directory, link->working_directory, strlen(link->working_directory) + 1);
    }
    if (how->show == SW_SHOWNORMAL && link->show != 0) {
        target.show = link->show;
    }
    memcpy(texts->file, link->target, strlen(link->target) + 1);

    return execute(texts, &target, true);
}

/*
 * A program, an .EXE, a .COM, a batch file or a PIF, is started with its
 * parameters (k32_start_program), the last three in the DOS host (ADR-269,
 * ADR-328, ADR-329); any other file is opened with the command the registry
 * names for its extension's class and the verb, the document in the place of
 * %1, the parameters dropped (ADR-190; Q79SHEX doc, doc_params). A document
 * must be there when its drive is served. A program or a document that is not
 * there is 2, below a directory that is not there too (Q79SHEX missing_dir,
 * Q113EXEC no_path), and a file no class takes, or a verb its class lacks,
 * 1155 (Q79SHEX noclass, noverb). With a class of the caller's own the file is
 * its document, whatever it is, and not looked for (Q113EXEC no_class).
 */
static ShellExecuted execute(ShellTexts *texts, const ShellExecution *how, bool by_shortcut)
{
    const char *file = texts->file;
    const char *directory = texts->directory;
    char *full = texts->full;
    const char *extension = NULL;
    uint32_t attributes = 0;
    int32_t part;

    if (how->class_name != NULL || how->class_key != 0) {
        return open_document(texts, how, NULL, file);
    }
    /* On another computer, and no network to look there (Q138ODD). */
    if ((file[0] == '\\' || file[0] == '/') && (file[1] == '\\' || file[1] == '/')) {
        return shell32_failed(ERROR_NO_NETWORK);
    }
    if (file[0] == '\0') {
        memcpy(texts->file, NO_FILE_FOLDER, sizeof(NO_FILE_FOLDER));
    }
    if (is_folder_verb(how->verb) && process_path_full(file, full, &part) == FilePathOk &&
        is_folder(full) && open_folder(texts, how->show)) {
        return shell32_folder_opened();
    }

    for (const char *at = file; *at != '\0'; at++) {
        if (*at == '.') {
            extension = at;
        } else if (*at == '\\' || *at == '/' || *at == ':') {
            extension = NULL;
        }
    }

    if (extension == NULL) {
        /* A file of that very name is a document no class takes. */
        if (process_path_full(file, full, &part) == FilePathOk &&
            volume_exists((uint8_t) full[0]) &&
            kernel32_served_attributes(full, &attributes) == ERROR_SUCCESS) {
            return shell32_failed(ERROR_NO_ASSOCIATION);
        }
        /*
         * A bare name the search cannot find is a program App Paths names,
         * with .EXE added, as Windows 95's Run starts "wordpad"
         * (PROVISIONAL); k32_start_program reads App Paths itself.
         */
        if (!shell_program(texts) &&
            (!app_paths_name(file, texts->program) || !k32_app_paths_known(texts->program))) {
            return shell32_failed(ERROR_FILE_NOT_FOUND);
        }
        file = texts->program;
    }
    if (extension == NULL || runs_itself(extension)) {
        if (how->verb != NULL && libk_strcasecmp(how->verb, "open") != 0) {
            return shell32_failed(k32_program_found(file, directory) ? ERROR_NO_ASSOCIATION
                                                                     : ERROR_FILE_NOT_FOUND);
        }
        return started(
            k32_start_program(file, texts->parameters, directory, (UINT) how->show, how->process));
    }

    file_path_error_t made = process_path_full(file, full, &part);

    if (made != FilePathOk) {
        return shell32_failed(made == FilePathBad ? ERROR_FILE_NOT_FOUND : ERROR_NO_ASSOCIATION);
    }
    if (volume_exists((uint8_t) full[0]) &&
        kernel32_served_attributes(full, &attributes) != ERROR_SUCCESS) {
        return shell32_failed(ERROR_FILE_NOT_FOUND);
    }

    if (!by_shortcut && libk_strcasecmp(extension, ".lnk") == 0 &&
        (how->verb == NULL || libk_strcasecmp(how->verb, "open") == 0)) {
        return open_shortcut(texts, how);
    }

    return open_document(texts, how, extension, full);
}

ShellExecuted shell32_execute(const ShellExecution *how)
{
    LoadSet *set;
    ShellTexts *texts = take_texts(&set);
    ShellExecuted executed = shell32_failed(ERROR_NOT_ENOUGH_MEMORY);

    if (texts == NULL) {
        return executed;
    }
    if (append(texts->file, sizeof(texts->file), how->file) &&
        append(texts->parameters, sizeof(texts->parameters), how->parameters) &&
        append(texts->directory, sizeof(texts->directory), how->directory)) {
        executed = execute(texts, how, false);
    }
    load_set_end(set);

    return executed;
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
