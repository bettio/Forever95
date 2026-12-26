/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

/*
 * What Visual Basic's runtimes import beside the window and drawing calls:
 *
 *   - Q119STB (/stubs): the calls Windows 95 exports only to fail: what each
 *     answers, the last error it leaves and the bytes it takes off the stack;
 *     and FlushInstructionCache, which works.
 *   - Q119OLE (/ole): OLE32's CoMarshalHresult, CoUnmarshalHresult, CoSetState,
 *     OleBuildVersion and OleGetAutoConvert, and StgCreateDocfile without a
 *     name.
 *
 * Every call is taken with GetProcAddress, so that the program starts where they
 * are not there and says so.
 */

#include "PROBE.H"

#define Q119_MARK 0x5A5A5A5AUL
#define Q119_COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))

static void q119_arm(void)
{
    SetLastError(Q119_MARK);
}

static void q119_error(void)
{
    DWORD error = GetLastError();

    if (error == Q119_MARK) {
        probe_str("err", "keep");
    } else {
        probe_u32("err", error);
    }
}

static FARPROC q119_find(const char *library, const char *name)
{
    HMODULE module = LoadLibrary(library);
    FARPROC call = module != NULL ? GetProcAddress(module, name) : NULL;

    if (call == NULL) {
        probe_start("absent");
        probe_str("f", name);
        probe_end();
    }
    return call;
}

/* Calls with count zeros; left is what the call did not take off the stack. */
static DWORD q119_call(FARPROC target, DWORD count, DWORD *left)
{
    DWORD answer;
    DWORD rest;

    __asm {
        push esi
        mov esi, esp
        mov ecx, count
        test ecx, ecx
        jz ready
    more:
        push 0
        dec ecx
        jnz more
    ready:
        call target
        mov answer, eax
        mov eax, esi
        sub eax, esp
        mov rest, eax
        mov esp, esi
        pop esi
    }
    *left = rest;
    return answer;
}

typedef struct Q119Stub
{
    const char *library;
    const char *name;
    DWORD words;
} Q119Stub;

static const Q119Stub q119_stubs[] = {
    {"KERNEL32.DLL", "FormatMessageW", 7},
    {"KERNEL32.DLL", "GetStringTypeExW", 5},
    {"KERNEL32.DLL", "lstrcmpiW", 2},
    {"KERNEL32.DLL", "LoadLibraryW", 1},
    {"USER32.DLL", "CharLowerBuffW", 2},
    {"USER32.DLL", "CharUpperBuffW", 2},
    {"USER32.DLL", "DispatchMessageW", 1},
    {"USER32.DLL", "FindWindowW", 2},
    {"USER32.DLL", "GetMessageW", 4},
    {"USER32.DLL", "PeekMessageW", 5},
    {"USER32.DLL", "PostMessageW", 4},
    {"USER32.DLL", "SetWindowsHookExW", 4},
    {"USER32.DLL", "VkKeyScanW", 1},
    {"GDI32.DLL", "GetTextFaceW", 3},
    {"GDI32.DLL", "GetTextMetricsW", 2},
    {"ADVAPI32.DLL", "DeregisterEventSource", 1},
    {"ADVAPI32.DLL", "RegCreateKeyW", 3},
    {"ADVAPI32.DLL", "RegDeleteKeyW", 2},
    {"ADVAPI32.DLL", "RegDeleteValueW", 2},
    {"ADVAPI32.DLL", "RegEnumKeyW", 4},
    {"ADVAPI32.DLL", "RegEnumValueW", 8},
    {"ADVAPI32.DLL", "RegOpenKeyW", 3},
    {"ADVAPI32.DLL", "RegQueryValueW", 4},
    {"ADVAPI32.DLL", "RegSetValueW", 5},
    {"ADVAPI32.DLL", "RegisterEventSourceA", 2},
    {"ADVAPI32.DLL", "ReportEventA", 9},
    {"ADVAPI32.DLL", "SetSecurityDescriptorDacl", 4},
};

typedef BOOL(WINAPI *Q119Flush)(HANDLE, const void *, DWORD);

static void q119_stub_entry(void)
{
    Q119Flush flush;
    DWORD index;

    probe_phase("stubs");
    for (index = 0; index < Q119_COUNT_OF(q119_stubs); index++) {
        FARPROC call = q119_find(q119_stubs[index].library, q119_stubs[index].name);
        DWORD left;
        DWORD answer;

        if (call == NULL) {
            continue;
        }
        q119_arm();
        answer = q119_call(call, q119_stubs[index].words, &left);
        probe_start("stub");
        probe_str("f", q119_stubs[index].name);
        probe_hex("r", answer);
        q119_error();
        probe_u32("left", left);
        probe_end();
    }
    probe_phase("flush");
    flush = (Q119Flush) q119_find("KERNEL32.DLL", "FlushInstructionCache");
    if (flush == NULL) {
        return;
    }
    q119_arm();
    probe_start("flush");
    probe_str("f", "all");
    probe_s32("r", flush(GetCurrentProcess(), NULL, 0));
    q119_error();
    probe_end();
    q119_arm();
    probe_start("flush");
    probe_str("f", "part");
    probe_s32("r", flush(GetCurrentProcess(), (const void *) q119_stub_entry, 16));
    q119_error();
    probe_end();
    q119_arm();
    probe_start("flush");
    probe_str("f", "bad handle");
    probe_s32("r", flush((HANDLE) 0x7FFE, NULL, 0));
    q119_error();
    probe_end();
    q119_arm();
    probe_start("flush");
    probe_str("f", "bad memory");
    probe_s32("r", flush(GetCurrentProcess(), (const void *) 16, 16));
    q119_error();
    probe_end();
}

/* OLE32. */

/* The interfaces by hand, their methods in order: these headers' own want OLE's libraries. */
typedef long Q119Result;

#define Q119_OK 0L
#define Q119_NOTIMPL ((Q119Result) 0x80004001UL)

#define Q119_READ 0x00000000UL
#define Q119_READWRITE 0x00000002UL
#define Q119_EXCLUSIVE 0x00000010UL
#define Q119_CREATE 0x00001000UL
#define Q119_TRANSACTED 0x00010000UL
#define Q119_DELETE 0x04000000UL

typedef struct Q119Stream
{
    const struct Q119StreamMethods *methods;
} Q119Stream;

typedef struct Q119StreamMethods
{
    Q119Result(WINAPI *query)(Q119Stream *, const void *, void **);
    DWORD(WINAPI *add)(Q119Stream *);
    DWORD(WINAPI *release)(Q119Stream *);
    Q119Result(WINAPI *read)(Q119Stream *, void *, DWORD, DWORD *);
    Q119Result(WINAPI *write)(Q119Stream *, const void *, DWORD, DWORD *);
    Q119Result(WINAPI *seek)(Q119Stream *, DWORD, DWORD, DWORD, DWORD *);
} Q119StreamMethods;

typedef struct Q119Stat
{
    WORD *name;
    DWORD type;
    DWORD size[2];
    FILETIME times[3];
    DWORD mode;
    DWORD locks;
    DWORD class_id[4];
    DWORD state;
    DWORD reserved;
} Q119Stat;

typedef struct Q119Storage
{
    const struct Q119StorageMethods *methods;
} Q119Storage;

typedef struct Q119StorageMethods
{
    Q119Result(WINAPI *query)(Q119Storage *, const void *, void **);
    DWORD(WINAPI *add)(Q119Storage *);
    DWORD(WINAPI *release)(Q119Storage *);
    Q119Result(WINAPI *create_stream)(Q119Storage *, const WORD *, DWORD, DWORD, DWORD,
                                      Q119Stream **);
    /* OpenStream, CreateStorage, OpenStorage, CopyTo, MoveElementTo. */
    FARPROC unused[5];
    Q119Result(WINAPI *commit)(Q119Storage *, DWORD);
    /* Revert, EnumElements, DestroyElement, RenameElement and the three that set. */
    FARPROC unused2[7];
    Q119Result(WINAPI *stat)(Q119Storage *, Q119Stat *, DWORD);
} Q119StorageMethods;

typedef struct Q119Object
{
    const struct Q119ObjectMethods *methods;
} Q119Object;

typedef struct Q119ObjectMethods
{
    Q119Result(WINAPI *query)(Q119Object *, const void *, void **);
    DWORD(WINAPI *add)(Q119Object *);
    DWORD(WINAPI *release)(Q119Object *);
} Q119ObjectMethods;

typedef Q119Result(WINAPI *Q119Initialize)(void *);
typedef Q119Result(WINAPI *Q119MakeStream)(HGLOBAL, BOOL, Q119Stream **);
typedef Q119Result(WINAPI *Q119Marshal)(Q119Stream *, Q119Result);
typedef Q119Result(WINAPI *Q119Unmarshal)(Q119Stream *, Q119Result *);
typedef Q119Result(WINAPI *Q119SetState)(Q119Object *);
typedef Q119Result(WINAPI *Q119GetState)(Q119Object **);
typedef DWORD(WINAPI *Q119Version)(void);
typedef Q119Result(WINAPI *Q119AutoConvert)(const DWORD *, DWORD *);
typedef Q119Result(WINAPI *Q119Docfile)(const WORD *, DWORD, DWORD, Q119Storage **);
typedef void(WINAPI *Q119Free)(void *);

/* An object that says when it is taken and let go. */
static DWORD q119_references = 1;

static Q119Result WINAPI q119_query(Q119Object *self, const void *wanted, void **object)
{
    (void) wanted;
    q119_references++;
    *object = self;
    probe_start("query");
    probe_u32("n", q119_references);
    probe_end();
    return Q119_OK;
}

static DWORD WINAPI q119_add(Q119Object *self)
{
    (void) self;
    q119_references++;
    probe_start("add");
    probe_u32("n", q119_references);
    probe_end();
    return q119_references;
}

static DWORD WINAPI q119_release(Q119Object *self)
{
    (void) self;
    q119_references--;
    probe_start("release");
    probe_u32("n", q119_references);
    probe_end();
    return q119_references;
}

static const Q119ObjectMethods q119_methods = {q119_query, q119_add, q119_release};
static Q119Object q119_object = {&q119_methods};

static void q119_result(const char *tag, const char *name, Q119Result answer)
{
    probe_start(tag);
    probe_str("f", name);
    probe_hex("r", (DWORD) answer);
    probe_end();
}

static void q119_hresults(void)
{
    Q119MakeStream make = (Q119MakeStream) q119_find("OLE32.DLL", "CreateStreamOnHGlobal");
    Q119Marshal marshal = (Q119Marshal) q119_find("OLE32.DLL", "CoMarshalHresult");
    Q119Unmarshal unmarshal = (Q119Unmarshal) q119_find("OLE32.DLL", "CoUnmarshalHresult");
    Q119Stream *stream = NULL;
    DWORD size[2];
    DWORD word = 0;
    Q119Result value = 0x1234;

    size[0] = 0xA5A5A5A5UL;
    probe_phase("hresult");
    if (make == NULL || marshal == NULL || unmarshal == NULL) {
        return;
    }
    if (make(NULL, TRUE, &stream) != Q119_OK) {
        return;
    }
    q119_result("marshal", "notimpl", marshal(stream, Q119_NOTIMPL));
    q119_result("marshal", "ok", marshal(stream, Q119_OK));
    stream->methods->seek(stream, 0, 0, FILE_CURRENT, size);
    probe_start("stream");
    probe_u32("cb", size[0]);
    stream->methods->seek(stream, 0, 0, FILE_BEGIN, NULL);
    stream->methods->read(stream, &word, sizeof(word), NULL);
    probe_hex("first", word);
    probe_end();
    stream->methods->seek(stream, 0, 0, FILE_BEGIN, NULL);
    q119_result("unmarshal", "first", unmarshal(stream, &value));
    q119_result("value", "first", value);
    q119_result("unmarshal", "second", unmarshal(stream, &value));
    q119_result("value", "second", value);
    value = 0x1234;
    q119_result("unmarshal", "past", unmarshal(stream, &value));
    q119_result("value", "past", value);
    stream->methods->release(stream);
}

static void q119_state(void)
{
    Q119SetState set = (Q119SetState) q119_find("OLE32.DLL", "CoSetState");
    Q119GetState get = (Q119GetState) q119_find("OLE32.DLL", "CoGetState");
    Q119Object *found = (Q119Object *) 0x1234;

    probe_phase("state");
    if (set == NULL) {
        return;
    }
    if (get != NULL) {
        q119_result("get", "none", get(&found));
        probe_start("found");
        probe_s32("null", found == NULL);
        probe_end();
    }
    q119_result("set", "object", set(&q119_object));
    if (get != NULL) {
        q119_result("get", "object", get(&found));
        probe_start("found");
        probe_s32("same", found == &q119_object);
        probe_end();
    }
    q119_result("set", "again", set(&q119_object));
    q119_result("set", "null", set(NULL));
    q119_result("set", "null again", set(NULL));
}

static void q119_convert(Q119AutoConvert call, const char *name, DWORD first)
{
    DWORD from[4];
    DWORD words[4];
    DWORD index;
    Q119Result answer;

    for (index = 0; index < 4; index++) {
        words[index] = 0xA5A5A5A5UL;
    }
    from[0] = first;
    from[1] = 0;
    from[2] = 0x000000C0UL;
    from[3] = 0x46000000UL;
    answer = call(from, words);
    probe_start("convert");
    probe_str("f", name);
    probe_hex("r", (DWORD) answer);
    probe_hex("a", words[0]);
    probe_hex("d", words[3]);
    probe_end();
}

static void q119_conversions(void)
{
    static const char plain_key[] = "CLSID\\{51190002-0000-0000-C000-000000000046}";
    static const char converted_key[] = "CLSID\\{51190003-0000-0000-C000-000000000046}";
    static const char target[] = "{51190004-0000-0000-C000-000000000046}";
    Q119AutoConvert call = (Q119AutoConvert) q119_find("OLE32.DLL", "OleGetAutoConvert");
    Q119Version version = (Q119Version) q119_find("OLE32.DLL", "OleBuildVersion");

    probe_phase("convert");
    if (version != NULL) {
        probe_start("version");
        probe_hex("r", version());
        probe_end();
    }
    if (call == NULL) {
        return;
    }
    RegSetValue(HKEY_CLASSES_ROOT, plain_key, REG_SZ, "Q119 plain", 10);
    RegSetValue(HKEY_CLASSES_ROOT, converted_key, REG_SZ, "Q119 converted", 14);
    RegSetValue(HKEY_CLASSES_ROOT,
                "CLSID\\{51190003-0000-0000-C000-000000000046}\\AutoConvertTo", REG_SZ, target, 38);
    q119_convert(call, "missing", 0x51190001UL);
    q119_convert(call, "plain", 0x51190002UL);
    q119_convert(call, "converted", 0x51190003UL);
    RegDeleteKey(HKEY_CLASSES_ROOT, "CLSID\\{51190003-0000-0000-C000-000000000046}\\AutoConvertTo");
    RegDeleteKey(HKEY_CLASSES_ROOT, converted_key);
    RegDeleteKey(HKEY_CLASSES_ROOT, plain_key);
}

static void q119_file_there(const char *when, const char *path)
{
    probe_start("file");
    probe_str("f", when);
    probe_s32("there", GetFileAttributes(path) != 0xFFFFFFFFUL);
    probe_end();
}

static void q119_docfile(Q119Docfile create, Q119Free free_memory, const char *name, DWORD mode)
{
    Q119Storage *storage = NULL;
    Q119Stream *stream = NULL;
    Q119Stat stat;
    Q119Result answer;
    static const WORD stream_name[] = {'Q', '1', '1', '9', 0};
    char path[MAX_PATH];
    char folder[MAX_PATH];
    DWORD index;

    answer = create(NULL, mode, 0, &storage);
    probe_start("docfile");
    probe_str("f", name);
    probe_hex("mode", mode);
    probe_hex("r", (DWORD) answer);
    probe_set("stg", storage);
    probe_end();
    if (storage == NULL) {
        return;
    }
    probe_zero(&stat, sizeof(stat));
    path[0] = '\0';
    answer = storage->methods->stat(storage, &stat, 0);
    if (stat.name != NULL) {
        for (index = 0; index < MAX_PATH - 1 && stat.name[index] != 0; index++) {
            path[index] = (char) stat.name[index];
        }
        path[index] = '\0';
        if (free_memory != NULL) {
            free_memory(stat.name);
        }
    }
    GetTempPath(sizeof(folder), folder);
    probe_start("stat");
    probe_hex("r", (DWORD) answer);
    probe_u32("type", stat.type);
    probe_u32("cb", stat.size[0]);
    probe_hex("mode", stat.mode);
    probe_s32("named", path[0] != '\0');
    folder[8] = '\0';
    for (index = 0; index < 8 && (path[index] | 0x20) == (folder[index] | 0x20); index++) {
    }
    probe_s32("temp", index == 8 || folder[index] == '\0');
    probe_end();
    q119_file_there("open", path);
    answer = storage->methods->create_stream(
        storage, stream_name, Q119_READWRITE | Q119_EXCLUSIVE | Q119_CREATE, 0, 0, &stream);
    q119_result("stream", name, answer);
    if (stream != NULL) {
        q119_result("write", name, stream->methods->write(stream, "0123456789", 10, NULL));
        stream->methods->release(stream);
    }
    q119_result("commit", name, storage->methods->commit(storage, 0));
    q119_file_there("committed", path);
    probe_start("free");
    probe_u32("r", storage->methods->release(storage));
    probe_end();
    q119_file_there("released", path);
    DeleteFile(path);
}

static void q119_ole_entry(void)
{
    Q119Initialize initialize = (Q119Initialize) q119_find("OLE32.DLL", "OleInitialize");
    Q119Docfile create = (Q119Docfile) q119_find("OLE32.DLL", "StgCreateDocfile");
    Q119Free free_memory = (Q119Free) q119_find("OLE32.DLL", "CoTaskMemFree");

    if (initialize != NULL) {
        q119_result("init", "ole", initialize(NULL));
    }
    q119_hresults();
    q119_state();
    q119_conversions();
    probe_phase("docfile");
    if (create == NULL) {
        return;
    }
    q119_docfile(create, free_memory, "plain", Q119_READWRITE | Q119_EXCLUSIVE | Q119_CREATE);
    /* As the runtimes ask for theirs. */
    q119_docfile(create, free_memory, "deleted", Q119_READWRITE | Q119_EXCLUSIVE | Q119_DELETE);
    q119_docfile(create, free_memory, "transacted",
                 Q119_READWRITE | Q119_EXCLUSIVE | Q119_DELETE | Q119_TRANSACTED);
    q119_docfile(create, free_memory, "readonly", Q119_READ | Q119_EXCLUSIVE);
}

void w95t_entry(void)
{
    int ole = probe_has_argument("/ole");

    probe_begin(ole ? "Q119OLE" : "Q119STB");
    probe_no_fault_box();
    if (ole) {
        q119_ole_entry();
    } else {
        q119_stub_entry();
    }
    probe_finish();
}
