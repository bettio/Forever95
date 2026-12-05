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
 * What Windows 95's own OLE32 answers for the calls our OLE32 made real
 * (ADR-251): every rule programs/ole32/ marks PROVISIONAL has a case here,
 * with the other answers those calls still owe beside them. Three entries
 * share this program, each with its own trace and every phase announced on a
 * "phase" line:
 *
 *   Q100OLE (/objects), nothing kept past the entry:
 *     - init: CoRegisterClassObject before any initialization, OleInitialize
 *       three times, CoInitialize after it;
 *     - malloc: the task allocator's AddRef and Release answers before and
 *       after OleInitialize, CoGetMalloc's other contexts, DidAlloc on the
 *       allocator's block, its middle, the process heap's, Global memory's, a
 *       private heap's, a static and NULL, GetSize;
 *     - guid: StringFromGUID2 at 39 and 38 characters; CLSIDFromString on
 *       NULL, both cases, text after the brace, a bad digit, an empty string
 *       and a ProgID nobody registered; IIDFromString, CLSIDFromProgID("");
 *     - class: class objects single use, multiple use for a local server,
 *       multi-separate, for a handler, for no context and with flags 3;
 *       CoGetClassObject with server information and with context 0x10;
 *       CoCreateInstance; a bogus cookie revoked;
 *     - lib: whether CoLoadLibrary's bAutoFree lets CoFreeUnusedLibraries
 *       unload the library;
 *     - lock: CoLockObjectExternal's unlock with no lock, before and after;
 *     - stream: streams on Global memory: Stat's and GlobalSize's sizes,
 *       SetSize with a high half, a clone's seek position, seeks out of range,
 *       Stat with no structure, a block given at its own size;
 *     - storage: a docfile on lock bytes: the root's Stat, the order of the
 *       elements made out of order, names' case, a stream's open mode, long
 *       and forbidden names, what the lock bytes hold afterwards;
 *     - compobj: "\1CompObj"'s bytes for a registered and a predefined
 *       format, read back; "\1Ole"'s bytes after SetConvertStg;
 *     - advise: both advise holders' EnumAdvise, with and without a pointer;
 *     - moniker: a composite's Enum both ways, a file moniker's Enum and the
 *       bytes its Save writes;
 *     - rot: one name registered twice: the answers, which object stands, a
 *       flag the table does not know;
 *     - accel: IsAccelerator on Alt from the message rather than the key, a
 *       count past the table, a command 0, the command word on a miss;
 *     - data: OleDuplicateData of a metafile picture; ReleaseStgMedium with a
 *       holder to release and with a file name not owned;
 *     - query: OleQueryCreateFromData's question to an object whose formats
 *       make nothing, OleQueryLinkFromData;
 *     - kids, each in a child that ends by itself: a class registered for a
 *       local server asked for one (what Windows 95's class table answers in
 *       the registering process), OleUninitialize once too often; then
 *       OleDuplicateData of a picture with no metafile, ReleaseStgMedium on a
 *       freed picture and a discarded block, each block's flags afterwards; a
 *       stream named ""; ReleaseStgMedium on a pointer it cannot read and
 *       with a holder that is not an object.
 *   Q100OREG (/classes), in HKEY_CLASSES_ROOT keys of its own, removed after:
 *     RegQueryValueA on keys with no default value, an empty one and none at
 *     all; CLSIDFromProgID and CLSIDFromString on ProgIDs, one naming
 *     another; ProgIDFromCLSID, OleRegGetUserType and OleRegGetMiscStatus on
 *     classes with values, with keys but no values, with empty values and
 *     with no key; CoTreatAsClass and CoGetTreatAsClass.
 *   Q100OCLP (/clipboard): OleSetClipboard with five formats and one of them
 *     twice: which calls reach the object and when, what USER32's clipboard
 *     lists before and after a render and after OleFlushClipboard, the owner,
 *     what OleGetClipboard's object asks and lists, OleIsCurrentClipboard;
 *     the clipboard's own formats are kept first and put back.
 *
 * Most of these rules are settled already: a case stays where ours differs, so
 * that a fix can be held against this trace, and where ours matches only when
 * it costs nothing beside another; the task allocator's Release count, a local
 * server's class in its own process and a key with no default value are open,
 * and measured. Every OLE32 call is taken with GetProcAddress, so the program
 * starts where one is missing and says which. Objects of this program count
 * their references and the interfaces they are asked for, and are never freed;
 * nothing is printed while OLE32 is inside a call of theirs.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"

#define Q100_OBJECTS_ID "Q100OLE"
#define Q100_CLASSES_ID "Q100OREG"
#define Q100_CLIP_ID "Q100OCLP"
#define Q100_OBJECTS "/objects"
#define Q100_CLASSES "/classes"
#define Q100_CLIP "/clipboard"
#define Q100_KID "/q100kid"
#define Q100_KID_SCM 1
#define Q100_KID_DATA 2
#define Q100_CODE 0x10000000UL
/* A local server asked for its class may wait on more than this process: room for it. */
#define Q100_KID_MS 12000UL
#define Q100_LATE_MS 30000UL
#define Q100_SENTINEL 0x9A9A9A9AUL
#define Q100_CLASS "W95T_Q100O"

/* OLE 2's names, which no header of this program declares. */
#define Q100_S_OK 0L
#define Q100_S_FALSE 1L
#define Q100_E_NOTIMPL ((LONG) 0x80004001UL)
#define Q100_E_NOINTERFACE ((LONG) 0x80004002UL)
#define Q100_E_POINTER ((LONG) 0x80004003UL)
#define Q100_DV_E_FORMATETC ((LONG) 0x80040064UL)
#define Q100_CLASS_E_NOAGGREGATION ((LONG) 0x80040110UL)

#define Q100_CLSCTX_INPROC_SERVER 0x1UL
#define Q100_CLSCTX_INPROC_HANDLER 0x2UL
#define Q100_CLSCTX_LOCAL_SERVER 0x4UL
#define Q100_REGCLS_SINGLEUSE 0UL
#define Q100_REGCLS_MULTIPLEUSE 1UL
#define Q100_REGCLS_MULTI_SEPARATE 2UL
#define Q100_MEMCTX_TASK 1UL
#define Q100_MEMCTX_SHARED 2UL

#define Q100_STGM_READ 0x00000000UL
#define Q100_STGM_READWRITE 0x00000002UL
#define Q100_STGM_SHARE_EXCLUSIVE 0x00000010UL
#define Q100_STGM_CREATE 0x00001000UL
#define Q100_STATFLAG_DEFAULT 0UL
#define Q100_SEEK_SET 0UL
#define Q100_SEEK_CUR 1UL

#define Q100_TYMED_NULL 0UL
#define Q100_TYMED_HGLOBAL 1UL
#define Q100_TYMED_FILE 2UL
#define Q100_TYMED_ISTREAM 4UL
#define Q100_TYMED_GDI 16UL
#define Q100_TYMED_MFPICT 32UL
#define Q100_DVASPECT_CONTENT 1UL
#define Q100_DATADIR_GET 1UL
#define Q100_ADVF_NODATA 1UL

#define Q100_FORMATS_MAX 8
#define Q100_LOG_MAX 40
#define Q100_ELEMENTS_MAX 12

typedef LONG Q100Result;
typedef DWORD(WINAPI *Q100Clock)(void);

typedef struct Q100Guid
{
    DWORD d1;
    WORD d2;
    WORD d3;
    BYTE d4[8];
} Q100Guid;

/* A ULARGE_INTEGER or LARGE_INTEGER, passed by value as OLE passes it. */
typedef struct Q100Pair
{
    DWORD low;
    DWORD high;
} Q100Pair;

/* STATSTG. */
typedef struct Q100Stat
{
    WORD *name;
    DWORD type;
    Q100Pair size;
    FILETIME mtime;
    FILETIME ctime;
    FILETIME atime;
    DWORD mode;
    DWORD locks;
    Q100Guid clsid;
    DWORD state;
    DWORD reserved;
} Q100Stat;

/* FORMATETC. */
typedef struct Q100Format
{
    WORD cf;
    void *device;
    DWORD aspect;
    LONG index;
    DWORD tymed;
} Q100Format;

/* STGMEDIUM: the handle is a stream, a storage or a file's name for those kinds. */
typedef struct Q100Medium
{
    DWORD tymed;
    void *handle;
    void *release;
} Q100Medium;

/* STATDATA. */
typedef struct Q100StatData
{
    Q100Format format;
    DWORD advf;
    void *sink;
    DWORD connection;
} Q100StatData;

/* ---- the tables of OLE's interfaces, each method in its slot --------------------------------- */

typedef struct Q100UnknownTable
{
    Q100Result(WINAPI *query)(void *self, const Q100Guid *iid, void **out);
    ULONG(WINAPI *add_ref)(void *self);
    ULONG(WINAPI *release)(void *self);
} Q100UnknownTable;

typedef struct Q100MallocTable
{
    Q100Result(WINAPI *query)(void *self, const Q100Guid *iid, void **out);
    ULONG(WINAPI *add_ref)(void *self);
    ULONG(WINAPI *release)(void *self);
    void *(WINAPI *alloc)(void *self, ULONG size);
    void *(WINAPI *realloc_block)(void *self, void *block, ULONG size);
    void(WINAPI *free_block)(void *self, void *block);
    ULONG(WINAPI *get_size)(void *self, void *block);
    int(WINAPI *did_alloc)(void *self, void *block);
} Q100MallocTable;

typedef struct Q100StreamTable
{
    Q100Result(WINAPI *query)(void *self, const Q100Guid *iid, void **out);
    ULONG(WINAPI *add_ref)(void *self);
    ULONG(WINAPI *release)(void *self);
    Q100Result(WINAPI *read)(void *self, void *bytes, ULONG count, ULONG *done);
    Q100Result(WINAPI *write)(void *self, const void *bytes, ULONG count, ULONG *done);
    Q100Result(WINAPI *seek)(void *self, Q100Pair move, DWORD origin, Q100Pair *at);
    Q100Result(WINAPI *set_size)(void *self, Q100Pair size);
    Q100Result(WINAPI *copy_to)(void *self, void *to, Q100Pair count, Q100Pair *read,
                                Q100Pair *written);
    Q100Result(WINAPI *commit)(void *self, DWORD flags);
    Q100Result(WINAPI *revert)(void *self);
    Q100Result(WINAPI *lock_region)(void *self, Q100Pair offset, Q100Pair count, DWORD type);
    Q100Result(WINAPI *unlock_region)(void *self, Q100Pair offset, Q100Pair count, DWORD type);
    Q100Result(WINAPI *stat)(void *self, Q100Stat *stat, DWORD flag);
    Q100Result(WINAPI *clone)(void *self, void **out);
} Q100StreamTable;

typedef struct Q100StorageTable
{
    Q100Result(WINAPI *query)(void *self, const Q100Guid *iid, void **out);
    ULONG(WINAPI *add_ref)(void *self);
    ULONG(WINAPI *release)(void *self);
    Q100Result(WINAPI *create_stream)(void *self, const WORD *name, DWORD mode, DWORD reserved1,
                                      DWORD reserved2, void **out);
    Q100Result(WINAPI *open_stream)(void *self, const WORD *name, void *reserved1, DWORD mode,
                                    DWORD reserved2, void **out);
    Q100Result(WINAPI *create_storage)(void *self, const WORD *name, DWORD mode, DWORD format,
                                       DWORD reserved, void **out);
    Q100Result(WINAPI *open_storage)(void *self, const WORD *name, void *priority, DWORD mode,
                                     void *exclude, DWORD reserved, void **out);
    Q100Result(WINAPI *copy_to)(void *self, DWORD count, const Q100Guid *iids, void *exclude,
                                void *to);
    Q100Result(WINAPI *move_element_to)(void *self, const WORD *name, void *to,
                                        const WORD *new_name, DWORD flags);
    Q100Result(WINAPI *commit)(void *self, DWORD flags);
    Q100Result(WINAPI *revert)(void *self);
    Q100Result(WINAPI *enum_elements)(void *self, DWORD reserved1, void *reserved2,
                                      DWORD reserved3, void **out);
    Q100Result(WINAPI *destroy_element)(void *self, const WORD *name);
    Q100Result(WINAPI *rename_element)(void *self, const WORD *old_name, const WORD *new_name);
    Q100Result(WINAPI *set_element_times)(void *self, const WORD *name, const FILETIME *created,
                                          const FILETIME *accessed, const FILETIME *modified);
    Q100Result(WINAPI *set_class)(void *self, const Q100Guid *clsid);
    Q100Result(WINAPI *set_state_bits)(void *self, DWORD bits, DWORD mask);
    Q100Result(WINAPI *stat)(void *self, Q100Stat *stat, DWORD flag);
} Q100StorageTable;

/* IEnumSTATSTG, IEnumSTATDATA, IEnumMoniker and IEnumFORMATETC: only the element differs. */
typedef struct Q100EnumTable
{
    Q100Result(WINAPI *query)(void *self, const Q100Guid *iid, void **out);
    ULONG(WINAPI *add_ref)(void *self);
    ULONG(WINAPI *release)(void *self);
    Q100Result(WINAPI *next)(void *self, ULONG count, void *out, ULONG *fetched);
    Q100Result(WINAPI *skip)(void *self, ULONG count);
    Q100Result(WINAPI *reset)(void *self);
    Q100Result(WINAPI *clone)(void *self, void **out);
} Q100EnumTable;

typedef struct Q100MonikerTable
{
    Q100Result(WINAPI *query)(void *self, const Q100Guid *iid, void **out);
    ULONG(WINAPI *add_ref)(void *self);
    ULONG(WINAPI *release)(void *self);
    Q100Result(WINAPI *get_class_id)(void *self, Q100Guid *clsid);
    Q100Result(WINAPI *is_dirty)(void *self);
    Q100Result(WINAPI *load)(void *self, void *stream);
    Q100Result(WINAPI *save)(void *self, void *stream, BOOL clear_dirty);
    Q100Result(WINAPI *get_size_max)(void *self, Q100Pair *size);
    Q100Result(WINAPI *bind_to_object)(void *self, void *context, void *left, const Q100Guid *iid,
                                       void **out);
    Q100Result(WINAPI *bind_to_storage)(void *self, void *context, void *left, const Q100Guid *iid,
                                        void **out);
    Q100Result(WINAPI *reduce)(void *self, void *context, DWORD how_far, void **left, void **out);
    Q100Result(WINAPI *compose_with)(void *self, void *right, BOOL only_if_not_generic,
                                     void **out);
    Q100Result(WINAPI *enum_parts)(void *self, BOOL forward, void **out);
    Q100Result(WINAPI *is_equal)(void *self, void *other);
    Q100Result(WINAPI *hash)(void *self, DWORD *hash);
    Q100Result(WINAPI *is_running)(void *self, void *context, void *left, void *newly_running);
    Q100Result(WINAPI *get_time)(void *self, void *context, void *left, FILETIME *time);
    Q100Result(WINAPI *inverse)(void *self, void **out);
    Q100Result(WINAPI *common_prefix)(void *self, void *other, void **out);
    Q100Result(WINAPI *relative_path)(void *self, void *other, void **out);
    Q100Result(WINAPI *get_display_name)(void *self, void *context, void *left, WORD **name);
    Q100Result(WINAPI *parse_display_name)(void *self, void *context, void *left, WORD *name,
                                           ULONG *eaten, void **out);
    Q100Result(WINAPI *is_system_moniker)(void *self, DWORD *kind);
} Q100MonikerTable;

typedef struct Q100TableTable
{
    Q100Result(WINAPI *query)(void *self, const Q100Guid *iid, void **out);
    ULONG(WINAPI *add_ref)(void *self);
    ULONG(WINAPI *release)(void *self);
    Q100Result(WINAPI *register_object)(void *self, DWORD flags, void *object, void *name,
                                        DWORD *cookie);
    Q100Result(WINAPI *revoke)(void *self, DWORD cookie);
    Q100Result(WINAPI *is_running)(void *self, void *name);
    Q100Result(WINAPI *get_object)(void *self, void *name, void **out);
} Q100TableTable;

typedef struct Q100DataHolderTable
{
    Q100Result(WINAPI *query)(void *self, const Q100Guid *iid, void **out);
    ULONG(WINAPI *add_ref)(void *self);
    ULONG(WINAPI *release)(void *self);
    Q100Result(WINAPI *advise)(void *self, void *data, Q100Format *format, DWORD advf, void *sink,
                               DWORD *connection);
    Q100Result(WINAPI *unadvise)(void *self, DWORD connection);
    Q100Result(WINAPI *enum_advise)(void *self, void **out);
} Q100DataHolderTable;

typedef struct Q100OleHolderTable
{
    Q100Result(WINAPI *query)(void *self, const Q100Guid *iid, void **out);
    ULONG(WINAPI *add_ref)(void *self);
    ULONG(WINAPI *release)(void *self);
    Q100Result(WINAPI *advise)(void *self, void *sink, DWORD *connection);
    Q100Result(WINAPI *unadvise)(void *self, DWORD connection);
    Q100Result(WINAPI *enum_advise)(void *self, void **out);
} Q100OleHolderTable;

/* IDataObject, for this program's own data objects and for OleGetClipboard's. */
typedef struct Q100DataTable
{
    Q100Result(WINAPI *query)(void *self, const Q100Guid *iid, void **out);
    ULONG(WINAPI *add_ref)(void *self);
    ULONG(WINAPI *release)(void *self);
    Q100Result(WINAPI *get_data)(void *self, Q100Format *format, Q100Medium *medium);
    Q100Result(WINAPI *get_data_here)(void *self, Q100Format *format, Q100Medium *medium);
    Q100Result(WINAPI *query_get_data)(void *self, Q100Format *format);
    Q100Result(WINAPI *get_canonical)(void *self, Q100Format *format, Q100Format *out);
    Q100Result(WINAPI *set_data)(void *self, Q100Format *format, Q100Medium *medium,
                                 BOOL release_it);
    Q100Result(WINAPI *enum_formats)(void *self, DWORD direction, void **out);
    Q100Result(WINAPI *advise)(void *self, Q100Format *format, DWORD advf, void *sink,
                               DWORD *connection);
    Q100Result(WINAPI *unadvise)(void *self, DWORD connection);
    Q100Result(WINAPI *enum_advise)(void *self, void **out);
} Q100DataTable;

typedef struct Q100FactoryTable
{
    Q100Result(WINAPI *query)(void *self, const Q100Guid *iid, void **out);
    ULONG(WINAPI *add_ref)(void *self);
    ULONG(WINAPI *release)(void *self);
    Q100Result(WINAPI *create_instance)(void *self, void *outer, const Q100Guid *iid, void **out);
    Q100Result(WINAPI *lock_server)(void *self, BOOL lock);
} Q100FactoryTable;

typedef struct Q100SinkTable
{
    Q100Result(WINAPI *query)(void *self, const Q100Guid *iid, void **out);
    ULONG(WINAPI *add_ref)(void *self);
    ULONG(WINAPI *release)(void *self);
    void(WINAPI *on_data_change)(void *self, Q100Format *format, Q100Medium *medium);
    void(WINAPI *on_view_change)(void *self, DWORD aspect, LONG index);
    void(WINAPI *on_rename)(void *self, void *moniker);
    void(WINAPI *on_save)(void *self);
    void(WINAPI *on_close)(void *self);
} Q100SinkTable;

typedef struct Q100PersistTable
{
    Q100Result(WINAPI *query)(void *self, const Q100Guid *iid, void **out);
    ULONG(WINAPI *add_ref)(void *self);
    ULONG(WINAPI *release)(void *self);
    Q100Result(WINAPI *get_class_id)(void *self, Q100Guid *clsid);
    Q100Result(WINAPI *is_dirty)(void *self);
    Q100Result(WINAPI *init_new)(void *self, void *storage);
    Q100Result(WINAPI *load)(void *self, void *storage);
    Q100Result(WINAPI *save)(void *self, void *storage, BOOL same);
    Q100Result(WINAPI *save_completed)(void *self, void *storage);
    Q100Result(WINAPI *hands_off_storage)(void *self);
} Q100PersistTable;

#define Q100_TABLE(object, type) (*(const type *const *) (object))

/* ---- this program's objects ------------------------------------------------------------------ */

/*
 * Every object begins with this: its references taken less those let go,
 * counted from 0, how often it was asked for an interface and the last one's
 * first word, and the interface besides IUnknown that it answers for.
 */
typedef struct Q100Head
{
    const void *table;
    LONG refs;
    DWORD asked;
    DWORD last;
    const Q100Guid *own;
} Q100Head;

typedef struct Q100Factory
{
    Q100Head head;
    DWORD made;
} Q100Factory;

/* One call that reached a data object, for the log a phase prints afterwards. */
typedef struct Q100Call
{
    char kind;
    WORD cf;
    DWORD tymed;
    Q100Result answer;
} Q100Call;

typedef struct Q100Data
{
    Q100Head head;
    Q100Format formats[Q100_FORMATS_MAX];
    DWORD count;
    int persist;
    DWORD gets;
    Q100Call log[Q100_LOG_MAX];
    DWORD logged;
} Q100Data;

typedef struct Q100FormatList
{
    const Q100EnumTable *table;
    LONG refs;
    Q100Data *data;
    DWORD position;
} Q100FormatList;

typedef struct Q100Sink
{
    Q100Head head;
    DWORD changes;
} Q100Sink;

typedef struct Q100Persist
{
    Q100Head head;
    DWORD calls;
} Q100Persist;

/* ---- GUIDs ----------------------------------------------------------------------------------- */

static const Q100Guid q100_guid_null = {0, 0, 0, {0, 0, 0, 0, 0, 0, 0, 0}};
static const Q100Guid q100_iid_unknown = {0x00000000UL, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const Q100Guid q100_iid_factory = {0x00000001UL, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const Q100Guid q100_iid_enum_format = {0x00000103UL, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const Q100Guid q100_iid_persist_storage = {0x0000010AUL, 0, 0,
                                                  {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const Q100Guid q100_iid_data = {0x0000010EUL, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const Q100Guid q100_iid_sink = {0x0000010FUL, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};

/*
 * This program's own classes, none of them in the registry but those
 * Q100OREG makes and removes: Data1 of 0x05A1nnnn, out of the two ranges
 * Windows gives OLE 1 classes, and every other part with letters in it, so a
 * GUID's text shows its case.
 */
#define Q100_CLASS_GUID(n)                                                                         \
    {0x05A10000UL | (n), 0xB7C8, 0x4E7D, {0x8F, 0x91, 0x6A, 0x2B, 0x3C, 0x4D, 0x5E, 0x6F}}
static const Q100Guid q100_class_a = Q100_CLASS_GUID(0x01);
static const Q100Guid q100_class_e = Q100_CLASS_GUID(0x02);
static const Q100Guid q100_class_z = Q100_CLASS_GUID(0x03);
static const Q100Guid q100_class_n = Q100_CLASS_GUID(0x04);
static const Q100Guid q100_class_single = Q100_CLASS_GUID(0x11);
static const Q100Guid q100_class_multi = Q100_CLASS_GUID(0x12);
static const Q100Guid q100_class_separate = Q100_CLASS_GUID(0x13);
static const Q100Guid q100_class_handler = Q100_CLASS_GUID(0x14);
static const Q100Guid q100_class_nothing = Q100_CLASS_GUID(0x15);
static const Q100Guid q100_class_flags = Q100_CLASS_GUID(0x16);
static const Q100Guid q100_class_local1 = Q100_CLASS_GUID(0x21);
static const Q100Guid q100_class_local2 = Q100_CLASS_GUID(0x22);

/* ---- OLE32's calls, taken by name ------------------------------------------------------------ */

typedef Q100Result(WINAPI *Q100Init)(void *reserved);
typedef void(WINAPI *Q100Void)(void);
typedef Q100Result(WINAPI *Q100GetMalloc)(DWORD context, void **out);
typedef void *(WINAPI *Q100TaskAlloc)(ULONG size);
typedef void(WINAPI *Q100TaskFree)(void *block);
typedef int(WINAPI *Q100GuidText)(const Q100Guid *guid, WORD *text, int cap);
typedef Q100Result(WINAPI *Q100TextGuid)(const WORD *text, Q100Guid *guid);
typedef Q100Result(WINAPI *Q100GuidString)(const Q100Guid *guid, WORD **text);
typedef Q100Result(WINAPI *Q100RegisterClass)(const Q100Guid *clsid, void *object, DWORD context,
                                              DWORD flags, DWORD *cookie);
typedef Q100Result(WINAPI *Q100Cookie)(DWORD cookie);
typedef Q100Result(WINAPI *Q100GetClass)(const Q100Guid *clsid, DWORD context, void *server,
                                         const Q100Guid *iid, void **out);
typedef Q100Result(WINAPI *Q100Create)(const Q100Guid *clsid, void *outer, DWORD context,
                                       const Q100Guid *iid, void **out);
typedef Q100Result(WINAPI *Q100LockExternal)(void *object, BOOL lock, BOOL last);
typedef HINSTANCE(WINAPI *Q100LoadLibrary)(const WORD *name, BOOL auto_free);
typedef BOOL(WINAPI *Q100IsAccel)(HACCEL accel, int count, MSG *message, WORD *command);
typedef Q100Result(WINAPI *Q100OnGlobal)(HGLOBAL memory, BOOL release, void **out);
typedef Q100Result(WINAPI *Q100GlobalOf)(void *object, HGLOBAL *memory);
typedef Q100Result(WINAPI *Q100MakeDocfile)(void *bytes, DWORD mode, DWORD reserved, void **out);
typedef Q100Result(WINAPI *Q100OpenDocfile)(void *bytes, void *priority, DWORD mode, void *exclude,
                                            DWORD reserved, void **out);
typedef Q100Result(WINAPI *Q100OneObject)(void *object);
typedef Q100Result(WINAPI *Q100WriteClass)(void *storage, const Q100Guid *clsid);
typedef Q100Result(WINAPI *Q100ReadClass)(void *storage, Q100Guid *clsid);
typedef Q100Result(WINAPI *Q100WriteFmt)(void *storage, UINT cf, const WORD *user_type);
typedef Q100Result(WINAPI *Q100ReadFmt)(void *storage, UINT *cf, WORD **user_type);
typedef Q100Result(WINAPI *Q100SetConvert)(void *storage, BOOL convert);
typedef Q100Result(WINAPI *Q100MakeOne)(void **out);
typedef Q100Result(WINAPI *Q100FileMoniker)(const WORD *path, void **out);
typedef Q100Result(WINAPI *Q100ItemMoniker)(const WORD *delimiter, const WORD *item, void **out);
typedef Q100Result(WINAPI *Q100Composite)(void *first, void *rest, void **out);
typedef Q100Result(WINAPI *Q100GetTable)(DWORD reserved, void **out);
typedef HANDLE(WINAPI *Q100Duplicate)(HANDLE source, WORD cf, UINT flags);
typedef void(WINAPI *Q100ReleaseMedium)(Q100Medium *medium);
typedef BOOL(WINAPI *Q100IsValid)(void *object);
typedef Q100Result(WINAPI *Q100UserType)(const Q100Guid *clsid, DWORD form, WORD **text);
typedef Q100Result(WINAPI *Q100MiscStatus)(const Q100Guid *clsid, DWORD aspect, DWORD *status);
typedef Q100Result(WINAPI *Q100TreatAs)(const Q100Guid *old_class, const Q100Guid *new_class);
typedef Q100Result(WINAPI *Q100GetTreatAs)(const Q100Guid *old_class, Q100Guid *new_class);
typedef Q100Result(WINAPI *Q100NoArgs)(void);
typedef HACCEL(WINAPI *Q100LoadAccel)(HINSTANCE instance, LPCSTR name);

typedef struct Q100Bind
{
    FARPROC *slot;
    const char *dll;
    const char *name;
} Q100Bind;

static Q100Init q100_ole_initialize;
static Q100Void q100_ole_uninitialize;
static Q100Init q100_co_initialize;
static Q100Void q100_co_uninitialize;
static Q100GetMalloc q100_get_malloc;
static Q100TaskAlloc q100_task_alloc;
static Q100TaskFree q100_task_free;
static Q100GuidText q100_string_from_guid;
static Q100TextGuid q100_clsid_from_string;
static Q100TextGuid q100_iid_from_string;
static Q100TextGuid q100_clsid_from_progid;
static Q100GuidString q100_progid_from_clsid;
static Q100RegisterClass q100_register_class;
static Q100Cookie q100_revoke_class;
static Q100GetClass q100_get_class_object;
static Q100Create q100_create_instance;
static Q100LockExternal q100_lock_external;
static Q100LoadLibrary q100_load_library;
static Q100Void q100_free_unused;
static Q100IsAccel q100_is_accelerator;
static Q100OnGlobal q100_stream_on_global;
static Q100GlobalOf q100_global_of_stream;
static Q100OnGlobal q100_bytes_on_global;
static Q100GlobalOf q100_global_of_bytes;
static Q100MakeDocfile q100_make_docfile;
static Q100OpenDocfile q100_open_docfile;
static Q100OneObject q100_is_storage;
static Q100WriteClass q100_write_class;
static Q100ReadClass q100_read_class;
static Q100WriteFmt q100_write_fmt;
static Q100ReadFmt q100_read_fmt;
static Q100SetConvert q100_set_convert;
static Q100OneObject q100_get_convert;
static Q100MakeOne q100_make_data_holder;
static Q100MakeOne q100_make_ole_holder;
static Q100FileMoniker q100_file_moniker;
static Q100ItemMoniker q100_item_moniker;
static Q100Composite q100_composite;
static Q100GetTable q100_running_table;
static Q100Duplicate q100_duplicate;
static Q100ReleaseMedium q100_release_medium;
static Q100OneObject q100_query_create;
static Q100OneObject q100_query_link;
static Q100IsValid q100_is_valid;
static Q100UserType q100_user_type;
static Q100MiscStatus q100_misc_status;
static Q100TreatAs q100_treat_as;
static Q100GetTreatAs q100_get_treat_as;
static Q100OneObject q100_set_clipboard;
static Q100MakeOne q100_get_clipboard;
static Q100NoArgs q100_flush_clipboard;
static Q100OneObject q100_is_current;
static Q100Clock q100_time_get_time;

static const Q100Bind q100_binds[] = {
    {(FARPROC *) &q100_ole_initialize, "OLE32.DLL", "OleInitialize"},
    {(FARPROC *) &q100_ole_uninitialize, "OLE32.DLL", "OleUninitialize"},
    {(FARPROC *) &q100_co_initialize, "OLE32.DLL", "CoInitialize"},
    {(FARPROC *) &q100_co_uninitialize, "OLE32.DLL", "CoUninitialize"},
    {(FARPROC *) &q100_get_malloc, "OLE32.DLL", "CoGetMalloc"},
    {(FARPROC *) &q100_task_alloc, "OLE32.DLL", "CoTaskMemAlloc"},
    {(FARPROC *) &q100_task_free, "OLE32.DLL", "CoTaskMemFree"},
    {(FARPROC *) &q100_string_from_guid, "OLE32.DLL", "StringFromGUID2"},
    {(FARPROC *) &q100_clsid_from_string, "OLE32.DLL", "CLSIDFromString"},
    {(FARPROC *) &q100_iid_from_string, "OLE32.DLL", "IIDFromString"},
    {(FARPROC *) &q100_clsid_from_progid, "OLE32.DLL", "CLSIDFromProgID"},
    {(FARPROC *) &q100_progid_from_clsid, "OLE32.DLL", "ProgIDFromCLSID"},
    {(FARPROC *) &q100_register_class, "OLE32.DLL", "CoRegisterClassObject"},
    {(FARPROC *) &q100_revoke_class, "OLE32.DLL", "CoRevokeClassObject"},
    {(FARPROC *) &q100_get_class_object, "OLE32.DLL", "CoGetClassObject"},
    {(FARPROC *) &q100_create_instance, "OLE32.DLL", "CoCreateInstance"},
    {(FARPROC *) &q100_lock_external, "OLE32.DLL", "CoLockObjectExternal"},
    {(FARPROC *) &q100_load_library, "OLE32.DLL", "CoLoadLibrary"},
    {(FARPROC *) &q100_free_unused, "OLE32.DLL", "CoFreeUnusedLibraries"},
    {(FARPROC *) &q100_is_accelerator, "OLE32.DLL", "IsAccelerator"},
    {(FARPROC *) &q100_stream_on_global, "OLE32.DLL", "CreateStreamOnHGlobal"},
    {(FARPROC *) &q100_global_of_stream, "OLE32.DLL", "GetHGlobalFromStream"},
    {(FARPROC *) &q100_bytes_on_global, "OLE32.DLL", "CreateILockBytesOnHGlobal"},
    {(FARPROC *) &q100_global_of_bytes, "OLE32.DLL", "GetHGlobalFromILockBytes"},
    {(FARPROC *) &q100_make_docfile, "OLE32.DLL", "StgCreateDocfileOnILockBytes"},
    {(FARPROC *) &q100_open_docfile, "OLE32.DLL", "StgOpenStorageOnILockBytes"},
    {(FARPROC *) &q100_is_storage, "OLE32.DLL", "StgIsStorageILockBytes"},
    {(FARPROC *) &q100_write_class, "OLE32.DLL", "WriteClassStg"},
    {(FARPROC *) &q100_read_class, "OLE32.DLL", "ReadClassStg"},
    {(FARPROC *) &q100_write_fmt, "OLE32.DLL", "WriteFmtUserTypeStg"},
    {(FARPROC *) &q100_read_fmt, "OLE32.DLL", "ReadFmtUserTypeStg"},
    {(FARPROC *) &q100_set_convert, "OLE32.DLL", "SetConvertStg"},
    {(FARPROC *) &q100_get_convert, "OLE32.DLL", "GetConvertStg"},
    {(FARPROC *) &q100_make_data_holder, "OLE32.DLL", "CreateDataAdviseHolder"},
    {(FARPROC *) &q100_make_ole_holder, "OLE32.DLL", "CreateOleAdviseHolder"},
    {(FARPROC *) &q100_file_moniker, "OLE32.DLL", "CreateFileMoniker"},
    {(FARPROC *) &q100_item_moniker, "OLE32.DLL", "CreateItemMoniker"},
    {(FARPROC *) &q100_composite, "OLE32.DLL", "CreateGenericComposite"},
    {(FARPROC *) &q100_running_table, "OLE32.DLL", "GetRunningObjectTable"},
    {(FARPROC *) &q100_duplicate, "OLE32.DLL", "OleDuplicateData"},
    {(FARPROC *) &q100_release_medium, "OLE32.DLL", "ReleaseStgMedium"},
    {(FARPROC *) &q100_query_create, "OLE32.DLL", "OleQueryCreateFromData"},
    {(FARPROC *) &q100_query_link, "OLE32.DLL", "OleQueryLinkFromData"},
    {(FARPROC *) &q100_is_valid, "OLE32.DLL", "IsValidInterface"},
    {(FARPROC *) &q100_user_type, "OLE32.DLL", "OleRegGetUserType"},
    {(FARPROC *) &q100_misc_status, "OLE32.DLL", "OleRegGetMiscStatus"},
    {(FARPROC *) &q100_treat_as, "OLE32.DLL", "CoTreatAsClass"},
    {(FARPROC *) &q100_get_treat_as, "OLE32.DLL", "CoGetTreatAsClass"},
    {(FARPROC *) &q100_set_clipboard, "OLE32.DLL", "OleSetClipboard"},
    {(FARPROC *) &q100_get_clipboard, "OLE32.DLL", "OleGetClipboard"},
    {(FARPROC *) &q100_flush_clipboard, "OLE32.DLL", "OleFlushClipboard"},
    {(FARPROC *) &q100_is_current, "OLE32.DLL", "OleIsCurrentClipboard"},
    {(FARPROC *) &q100_time_get_time, "WINMM.DLL", "timeGetTime"},
};

/* ---- state ----------------------------------------------------------------------------------- */

static const char *q100_id;
static int q100_mode;
static HINSTANCE q100_instance;
static DWORD q100_started;
static const char *q100_phase_name;
static DWORD q100_phase_start;
static WORD q100_wide_text[4][80];
static DWORD q100_wide_next;
static BYTE q100_bytes[512];
static DWORD q100_static_block[8];
static UINT q100_cf_private;
static UINT q100_cf_stream;
static UINT q100_cf_format;

/* ---- helpers --------------------------------------------------------------------------------- */

static DWORD q100_now(void)
{
    return q100_time_get_time != NULL ? q100_time_get_time() : GetTickCount();
}

static void q100_bind(int quiet)
{
    DWORD index;
    DWORD found = 0;
    DWORD missing = 0;
    const char *first = "-";

    for (index = 0; index < sizeof(q100_binds) / sizeof(q100_binds[0]); index++) {
        const Q100Bind *bind = &q100_binds[index];
        HMODULE module = GetModuleHandleA(bind->dll);

        if (module == NULL) {
            module = LoadLibraryA(bind->dll);
        }
        *bind->slot = module != NULL ? GetProcAddress(module, bind->name) : NULL;
        if (*bind->slot != NULL) {
            found++;
        } else {
            if (missing == 0) {
                first = bind->name;
            }
            missing++;
        }
    }
    if (quiet) {
        return;
    }
    probe_start("bind");
    probe_u32("found", found);
    probe_u32("miss", missing);
    probe_str("first", first);
    probe_end();
    probe_start("clk");
    probe_str("src", q100_time_get_time != NULL ? "mm" : "tick");
    probe_end();
}

static void q100_phase_end(void)
{
    if (q100_phase_name == NULL) {
        return;
    }
    probe_start("time");
    probe_str("p", q100_phase_name);
    probe_u32("el", (GetTickCount() - q100_phase_start + 250) / 500);
    probe_end();
    q100_phase_name = NULL;
}

static void q100_phase(const char *name)
{
    q100_phase_end();
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
    q100_phase_name = name;
    q100_phase_start = GetTickCount();
}

static int q100_too_late(const char *phase)
{
    if (GetTickCount() - q100_started < Q100_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", phase);
    probe_end();
    return 1;
}

static void q100_absent(const char *name)
{
    probe_start("absent");
    probe_str("f", name);
    probe_end();
}

/* @p text, ASCII, as a wide string in one of four buffers that later calls reuse. */
static const WORD *q100_w(const char *text)
{
    WORD *out = q100_wide_text[q100_wide_next];
    DWORD index;

    q100_wide_next = (q100_wide_next + 1) % 4;
    for (index = 0; text[index] != '\0' && index + 1 < 80; index++) {
        out[index] = (WORD) (BYTE) text[index];
    }
    out[index] = 0;
    return out;
}

/* A wide string as ASCII, '?' for every character past it, into @p cap bytes. */
static void q100_narrow(char *out, const WORD *text, DWORD cap)
{
    DWORD index = 0;

    if (text != NULL) {
        for (; text[index] != 0 && index + 1 < cap; index++) {
            out[index] = text[index] < 0x80 ? (char) text[index] : '?';
        }
    }
    out[index] = '\0';
}

/* A wide text field, "null" for none. */
static void q100_wide_field(const char *key, const WORD *text)
{
    char narrow[64];

    if (text == NULL) {
        probe_str(key, "null");
        return;
    }
    q100_narrow(narrow, text, sizeof(narrow));
    probe_str(key, narrow);
}

static int q100_same_guid(const Q100Guid *left, const Q100Guid *right)
{
    const BYTE *a = (const BYTE *) left;
    const BYTE *b = (const BYTE *) right;
    DWORD index;

    for (index = 0; index < sizeof(Q100Guid); index++) {
        if (a[index] != b[index]) {
            return 0;
        }
    }
    return 1;
}

static void q100_fill(void *memory, BYTE value, DWORD size)
{
    BYTE *bytes = (BYTE *) memory;
    DWORD index;

    for (index = 0; index < size; index++) {
        bytes[index] = value;
    }
}

/* A structure copied byte by byte: an assignment would make the compiler call memcpy. */
static void q100_move(void *to, const void *from, DWORD size)
{
    BYTE *out = (BYTE *) to;
    const BYTE *in = (const BYTE *) from;
    DWORD index;

    for (index = 0; index < size; index++) {
        out[index] = in[index];
    }
}

static void q100_copy(char *to, const char *from, DWORD cap)
{
    DWORD index;

    for (index = 0; from[index] != '\0' && index + 1 < cap; index++) {
        to[index] = from[index];
    }
    to[index] = '\0';
}

/* A GUID's text as OLE writes it, in capitals, into 39 bytes. */
static void q100_guid_text(const Q100Guid *guid, char *out)
{
    static const char digits[] = "0123456789ABCDEF";
    DWORD at = 0;
    int shift;
    DWORD index;

    out[at++] = '{';
    for (shift = 28; shift >= 0; shift -= 4) {
        out[at++] = digits[(guid->d1 >> shift) & 0xF];
    }
    out[at++] = '-';
    for (shift = 12; shift >= 0; shift -= 4) {
        out[at++] = digits[(guid->d2 >> shift) & 0xF];
    }
    out[at++] = '-';
    for (shift = 12; shift >= 0; shift -= 4) {
        out[at++] = digits[(guid->d3 >> shift) & 0xF];
    }
    out[at++] = '-';
    for (index = 0; index < 8; index++) {
        if (index == 2) {
            out[at++] = '-';
        }
        out[at++] = digits[guid->d4[index] >> 4];
        out[at++] = digits[guid->d4[index] & 0xF];
    }
    out[at++] = '}';
    out[at] = '\0';
}

/* Up to 36 bytes as h1 to h3, 24 hex digits each, on the line being built. */
static void q100_hex_fields(const BYTE *bytes, DWORD count)
{
    static const char digits[] = "0123456789ABCDEF";
    static const char *const keys[3] = {"h1", "h2", "h3"};
    char field[25];
    DWORD part;
    DWORD index;

    for (part = 0; part < 3 && part * 12 < count; part++) {
        DWORD length = 0;

        for (index = part * 12; index < count && index < part * 12 + 12; index++) {
            field[length++] = digits[bytes[index] >> 4];
            field[length++] = digits[bytes[index] & 0xF];
        }
        field[length] = '\0';
        probe_str(keys[part], field);
    }
}

/* Every byte of @p bytes, 36 to an "hx" line. */
static void q100_dump(const char *name, const BYTE *bytes, DWORD count)
{
    DWORD offset;

    for (offset = 0; offset < count; offset += 36) {
        probe_start("hx");
        probe_str("f", name);
        probe_u32("o", offset);
        q100_hex_fields(bytes + offset, count - offset < 36 ? count - offset : 36);
        probe_end();
    }
}

static ULONG q100_release(void *object)
{
    return object != NULL ? Q100_TABLE(object, Q100UnknownTable)->release(object) : 0;
}

/* A clipboard format's name for a trace: the predefined by number, the rest by name. */
static void q100_cf_field(const char *key, UINT cf)
{
    char name[40];

    if (cf == q100_cf_private && cf != 0) {
        probe_str(key, "priv");
    } else if (cf == q100_cf_stream && cf != 0) {
        probe_str(key, "strm");
    } else if (cf >= 0xC000 && GetClipboardFormatNameA(cf, name, sizeof(name)) > 0) {
        probe_str(key, name);
    } else {
        probe_u32(key, cf);
    }
}

/* ---- the counting objects -------------------------------------------------------------------- */

static Q100Result WINAPI q100_head_query(void *self, const Q100Guid *iid, void **out)
{
    Q100Head *head = (Q100Head *) self;

    head->asked++;
    head->last = iid != NULL ? iid->d1 : 0xFFFFFFFFUL;
    if (out == NULL) {
        return Q100_E_POINTER;
    }
    if (iid != NULL && (q100_same_guid(iid, &q100_iid_unknown) ||
                        (head->own != NULL && q100_same_guid(iid, head->own)))) {
        *out = self;
        head->refs++;
        return Q100_S_OK;
    }
    *out = NULL;
    return Q100_E_NOINTERFACE;
}

static ULONG WINAPI q100_head_add_ref(void *self)
{
    Q100Head *head = (Q100Head *) self;

    head->refs++;
    return (ULONG) head->refs;
}

static ULONG WINAPI q100_head_release(void *self)
{
    Q100Head *head = (Q100Head *) self;

    head->refs--;
    return (ULONG) head->refs;
}

static const Q100UnknownTable q100_thing_table = {q100_head_query, q100_head_add_ref,
                                                  q100_head_release};

static Q100Head q100_thing_one = {&q100_thing_table, 0, 0, 0, NULL};
static Q100Head q100_thing_two = {&q100_thing_table, 0, 0, 0, NULL};
static Q100Head q100_made_thing = {&q100_thing_table, 0, 0, 0, NULL};

static Q100Result WINAPI q100_factory_make(void *self, void *outer, const Q100Guid *iid, void **out)
{
    Q100Factory *factory = (Q100Factory *) self;

    factory->made++;
    if (out == NULL) {
        return Q100_E_POINTER;
    }
    *out = NULL;
    if (outer != NULL) {
        return Q100_CLASS_E_NOAGGREGATION;
    }
    return q100_head_query(&q100_made_thing, iid, out);
}

static Q100Result WINAPI q100_factory_lock(void *self, BOOL lock)
{
    (void) self;
    (void) lock;
    return Q100_S_OK;
}

static const Q100FactoryTable q100_factory_table = {q100_head_query, q100_head_add_ref,
                                                    q100_head_release, q100_factory_make,
                                                    q100_factory_lock};

static Q100Factory q100_factory_one = {{&q100_factory_table, 0, 0, 0, &q100_iid_factory}, 0};
static Q100Factory q100_factory_two = {{&q100_factory_table, 0, 0, 0, &q100_iid_factory}, 0};

static void WINAPI q100_sink_change(void *self, Q100Format *format, Q100Medium *medium)
{
    (void) format;
    (void) medium;
    ((Q100Sink *) self)->changes++;
}

static void WINAPI q100_sink_view(void *self, DWORD aspect, LONG index)
{
    (void) self;
    (void) aspect;
    (void) index;
}

static void WINAPI q100_sink_rename(void *self, void *moniker)
{
    (void) self;
    (void) moniker;
}

static void WINAPI q100_sink_nothing(void *self)
{
    (void) self;
}

static const Q100SinkTable q100_sink_table = {
    q100_head_query, q100_head_add_ref, q100_head_release, q100_sink_change,
    q100_sink_view,  q100_sink_rename,  q100_sink_nothing, q100_sink_nothing,
};

static Q100Sink q100_sink = {{&q100_sink_table, 0, 0, 0, &q100_iid_sink}, 0};

static Q100Result WINAPI q100_persist_class(void *self, Q100Guid *clsid)
{
    ((Q100Persist *) self)->calls++;
    if (clsid != NULL) {
        *clsid = q100_class_a;
    }
    return Q100_S_OK;
}

static Q100Result WINAPI q100_persist_plain(void *self)
{
    ((Q100Persist *) self)->calls++;
    return Q100_E_NOTIMPL;
}

static Q100Result WINAPI q100_persist_storage(void *self, void *storage)
{
    (void) storage;
    ((Q100Persist *) self)->calls++;
    return Q100_E_NOTIMPL;
}

static Q100Result WINAPI q100_persist_save(void *self, void *storage, BOOL same)
{
    (void) storage;
    (void) same;
    ((Q100Persist *) self)->calls++;
    return Q100_E_NOTIMPL;
}

static const Q100PersistTable q100_persist_table = {
    q100_head_query,      q100_head_add_ref,    q100_head_release,    q100_persist_class,
    q100_persist_plain,   q100_persist_storage, q100_persist_storage, q100_persist_save,
    q100_persist_storage, q100_persist_plain,
};

static Q100Persist q100_persist = {{&q100_persist_table, 0, 0, 0, &q100_iid_persist_storage}, 0};

/* ---- the data object ------------------------------------------------------------------------- */

static void q100_data_log(Q100Data *data, char kind, const Q100Format *format, Q100Result answer)
{
    Q100Call *call;

    if (data->logged >= Q100_LOG_MAX) {
        return;
    }
    call = &data->log[data->logged++];
    call->kind = kind;
    call->cf = format != NULL ? format->cf : 0;
    call->tymed = format != NULL ? format->tymed : 0;
    call->answer = answer;
}

/* The data object also answers for IPersistStorage, through an object of its own, when told to. */
static Q100Result WINAPI q100_data_query(void *self, const Q100Guid *iid, void **out)
{
    Q100Data *data = (Q100Data *) self;

    if (iid != NULL && out != NULL && data->persist &&
        q100_same_guid(iid, &q100_iid_persist_storage)) {
        data->head.asked++;
        data->head.last = iid->d1;
        *out = &q100_persist;
        q100_persist.head.refs++;
        return Q100_S_OK;
    }
    return q100_head_query(self, iid, out);
}

/* A Global block holding @p count bytes of @p bytes. */
static HGLOBAL q100_block(const void *bytes, DWORD count)
{
    HGLOBAL block = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, count);
    BYTE *to = block != NULL ? (BYTE *) GlobalLock(block) : NULL;
    DWORD index;

    if (to == NULL) {
        if (block != NULL) {
            GlobalFree(block);
        }
        return NULL;
    }
    for (index = 0; index < count; index++) {
        to[index] = ((const BYTE *) bytes)[index];
    }
    GlobalUnlock(block);
    return block;
}

/* A metafile picture of a black square, in a block of its own. */
static HGLOBAL q100_picture(void)
{
    HDC dc = CreateMetaFileA(NULL);
    HMETAFILE metafile;
    HGLOBAL block;
    METAFILEPICT *picture;

    if (dc == NULL) {
        return NULL;
    }
    PatBlt(dc, 0, 0, 10, 10, BLACKNESS);
    metafile = CloseMetaFile(dc);
    block = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, sizeof(METAFILEPICT));
    picture = block != NULL ? (METAFILEPICT *) GlobalLock(block) : NULL;
    if (picture == NULL) {
        if (block != NULL) {
            GlobalFree(block);
        }
        DeleteMetaFile(metafile);
        return NULL;
    }
    picture->mm = MM_ANISOTROPIC;
    picture->xExt = 1000;
    picture->yExt = 500;
    picture->hMF = metafile;
    GlobalUnlock(block);
    return block;
}

static const char q100_text[] = "Q100 clip text";
static const char q100_stream_text[] = "Q100 stream";
static const BYTE q100_private_bytes[16] = {'Q', '1', '0', '0', 1, 2,  3,  4,
                                            5,   6,   7,   8,   9, 10, 11, 12};
static const BYTE q100_bitmap_bits[16] = {0xFF, 0, 0x81, 0, 0xBD, 0, 0xA5, 0,
                                          0xA5, 0, 0xBD, 0, 0x81, 0, 0xFF, 0};

/* What each offered format renders: the medium the caller asked for, if it is the one offered. */
static Q100Result q100_render(const Q100Format *format, Q100Medium *medium)
{
    void *stream = NULL;
    ULONG written = 0;
    Q100Pair start;

    if (format->cf == CF_TEXT && (format->tymed & Q100_TYMED_HGLOBAL) != 0) {
        medium->tymed = Q100_TYMED_HGLOBAL;
        medium->handle = q100_block(q100_text, sizeof(q100_text));
    } else if (format->cf == q100_cf_private && (format->tymed & Q100_TYMED_HGLOBAL) != 0) {
        medium->tymed = Q100_TYMED_HGLOBAL;
        medium->handle = q100_block(q100_private_bytes, sizeof(q100_private_bytes));
    } else if ((format->cf == q100_cf_stream || format->cf == CF_TEXT) &&
               (format->tymed & Q100_TYMED_ISTREAM) != 0 && q100_stream_on_global != NULL &&
               q100_stream_on_global(NULL, TRUE, &stream) == Q100_S_OK) {
        Q100_TABLE(stream, Q100StreamTable)
            ->write(stream, q100_stream_text, sizeof(q100_stream_text) - 1, &written);
        start.low = 0;
        start.high = 0;
        Q100_TABLE(stream, Q100StreamTable)->seek(stream, start, Q100_SEEK_SET, NULL);
        medium->tymed = Q100_TYMED_ISTREAM;
        medium->handle = stream;
    } else if (format->cf == CF_METAFILEPICT && (format->tymed & Q100_TYMED_MFPICT) != 0) {
        medium->tymed = Q100_TYMED_MFPICT;
        medium->handle = q100_picture();
    } else if (format->cf == CF_BITMAP && (format->tymed & Q100_TYMED_GDI) != 0) {
        medium->tymed = Q100_TYMED_GDI;
        medium->handle = CreateBitmap(8, 8, 1, 1, q100_bitmap_bits);
    } else {
        return Q100_DV_E_FORMATETC;
    }
    medium->release = NULL;
    return medium->handle != NULL ? Q100_S_OK : (LONG) 0x8007000EUL;
}

static int q100_offers(const Q100Data *data, const Q100Format *format)
{
    DWORD index;

    for (index = 0; index < data->count; index++) {
        if (data->formats[index].cf == format->cf &&
            (data->formats[index].tymed & format->tymed) != 0) {
            return 1;
        }
    }
    return 0;
}

static Q100Result WINAPI q100_data_get(void *self, Q100Format *format, Q100Medium *medium)
{
    Q100Data *data = (Q100Data *) self;
    Q100Result answer = Q100_DV_E_FORMATETC;

    data->gets++;
    if (format == NULL || medium == NULL) {
        answer = (LONG) 0x80070057UL;
    } else {
        medium->tymed = Q100_TYMED_NULL;
        medium->handle = NULL;
        medium->release = NULL;
        /* Formats 0x300 to 0x3FF are GDI objects USER32 deletes itself: offered, never given. */
        if (q100_offers(data, format) && (format->cf < 0x0300 || format->cf > 0x03FF)) {
            answer = q100_render(format, medium);
        }
    }
    q100_data_log(data, 'g', format, answer);
    return answer;
}

static Q100Result WINAPI q100_data_get_here(void *self, Q100Format *format, Q100Medium *medium)
{
    (void) medium;
    q100_data_log((Q100Data *) self, 'h', format, Q100_E_NOTIMPL);
    return Q100_E_NOTIMPL;
}

static Q100Result WINAPI q100_data_query_get(void *self, Q100Format *format)
{
    Q100Data *data = (Q100Data *) self;
    Q100Result answer =
        format != NULL && q100_offers(data, format) ? Q100_S_OK : Q100_DV_E_FORMATETC;

    q100_data_log(data, 'q', format, answer);
    return answer;
}

static Q100Result WINAPI q100_data_canonical(void *self, Q100Format *format, Q100Format *out)
{
    q100_data_log((Q100Data *) self, 'c', format, Q100_E_NOTIMPL);
    if (out != NULL) {
        out->device = NULL;
    }
    return Q100_E_NOTIMPL;
}

static Q100Result WINAPI q100_data_set(void *self, Q100Format *format, Q100Medium *medium,
                                       BOOL release_it)
{
    (void) medium;
    (void) release_it;
    q100_data_log((Q100Data *) self, 's', format, Q100_E_NOTIMPL);
    return Q100_E_NOTIMPL;
}

static Q100Result WINAPI q100_data_enum(void *self, DWORD direction, void **out);

static Q100Result WINAPI q100_data_advise(void *self, Q100Format *format, DWORD advf, void *sink,
                                          DWORD *connection)
{
    (void) advf;
    (void) sink;
    if (connection != NULL) {
        *connection = 0;
    }
    q100_data_log((Q100Data *) self, 'a', format, (LONG) 0x80040003UL);
    return (LONG) 0x80040003UL;
}

static Q100Result WINAPI q100_data_unadvise(void *self, DWORD connection)
{
    (void) self;
    (void) connection;
    return (LONG) 0x80040003UL;
}

static Q100Result WINAPI q100_data_enum_advise(void *self, void **out)
{
    (void) self;
    if (out != NULL) {
        *out = NULL;
    }
    return (LONG) 0x80040003UL;
}

static const Q100DataTable q100_data_table = {
    q100_data_query,     q100_head_add_ref, q100_head_release, q100_data_get,
    q100_data_get_here,  q100_data_query_get, q100_data_canonical, q100_data_set,
    q100_data_enum,      q100_data_advise,  q100_data_unadvise, q100_data_enum_advise,
};

static Q100Data q100_data;

/* ---- the data object's list of formats ------------------------------------------------------- */

static Q100Result WINAPI q100_list_query(void *self, const Q100Guid *iid, void **out)
{
    Q100FormatList *list = (Q100FormatList *) self;

    if (out == NULL) {
        return Q100_E_POINTER;
    }
    if (iid != NULL &&
        (q100_same_guid(iid, &q100_iid_unknown) || q100_same_guid(iid, &q100_iid_enum_format))) {
        *out = self;
        list->refs++;
        return Q100_S_OK;
    }
    *out = NULL;
    return Q100_E_NOINTERFACE;
}

static ULONG WINAPI q100_list_add_ref(void *self)
{
    return (ULONG) ++((Q100FormatList *) self)->refs;
}

static ULONG WINAPI q100_list_release(void *self)
{
    Q100FormatList *list = (Q100FormatList *) self;
    LONG left = --list->refs;

    if (left == 0) {
        HeapFree(GetProcessHeap(), 0, list);
    }
    return (ULONG) left;
}

static Q100Result WINAPI q100_list_next(void *self, ULONG count, void *out, ULONG *fetched)
{
    Q100FormatList *list = (Q100FormatList *) self;
    Q100Format *formats = (Q100Format *) out;
    ULONG given = 0;

    if (out == NULL) {
        return (LONG) 0x80070057UL;
    }
    while (given < count && list->position < list->data->count) {
        q100_move(&formats[given++], &list->data->formats[list->position++], sizeof(Q100Format));
    }
    if (fetched != NULL) {
        *fetched = given;
    }
    q100_data_log(list->data, 'n', NULL, (LONG) given);
    list->data->log[list->data->logged - 1].tymed = count;
    return given == count ? Q100_S_OK : Q100_S_FALSE;
}

static Q100Result WINAPI q100_list_skip(void *self, ULONG count)
{
    Q100FormatList *list = (Q100FormatList *) self;
    DWORD left = list->data->count - list->position;

    list->position += count < left ? count : left;
    return count <= left ? Q100_S_OK : Q100_S_FALSE;
}

static Q100Result WINAPI q100_list_reset(void *self)
{
    ((Q100FormatList *) self)->position = 0;
    return Q100_S_OK;
}

static Q100Result WINAPI q100_list_clone(void *self, void **out);

static const Q100EnumTable q100_list_table = {q100_list_query, q100_list_add_ref, q100_list_release,
                                              q100_list_next,  q100_list_skip,    q100_list_reset,
                                              q100_list_clone};

static Q100FormatList *q100_list_new(Q100Data *data, DWORD position)
{
    Q100FormatList *list =
        (Q100FormatList *) HeapAlloc(GetProcessHeap(), 0, sizeof(Q100FormatList));

    if (list != NULL) {
        list->table = &q100_list_table;
        list->refs = 1;
        list->data = data;
        list->position = position;
    }
    return list;
}

static Q100Result WINAPI q100_list_clone(void *self, void **out)
{
    Q100FormatList *list = (Q100FormatList *) self;

    if (out == NULL) {
        return (LONG) 0x80070057UL;
    }
    *out = q100_list_new(list->data, list->position);
    return *out != NULL ? Q100_S_OK : (LONG) 0x8007000EUL;
}

static Q100Result WINAPI q100_data_enum(void *self, DWORD direction, void **out)
{
    Q100Data *data = (Q100Data *) self;
    Q100Format asked;

    asked.cf = 0;
    asked.tymed = direction;
    if (out == NULL) {
        return (LONG) 0x80070057UL;
    }
    *out = NULL;
    if (direction != Q100_DATADIR_GET) {
        q100_data_log(data, 'e', &asked, Q100_E_NOTIMPL);
        return Q100_E_NOTIMPL;
    }
    *out = q100_list_new(data, 0);
    q100_data_log(data, 'e', &asked, *out != NULL ? Q100_S_OK : (LONG) 0x8007000EUL);
    return *out != NULL ? Q100_S_OK : (LONG) 0x8007000EUL;
}

static void q100_data_offer(Q100Data *data, UINT cf, DWORD tymed)
{
    Q100Format *format;

    if (data->count >= Q100_FORMATS_MAX) {
        return;
    }
    format = &data->formats[data->count++];
    format->cf = (WORD) cf;
    format->device = NULL;
    format->aspect = Q100_DVASPECT_CONTENT;
    format->index = -1;
    format->tymed = tymed;
}

/* The data object made new: no formats, no calls, no references, no IPersistStorage. */
static Q100Data *q100_data_new(int persist)
{
    probe_zero(&q100_data, sizeof(q100_data));
    q100_data.head.table = &q100_data_table;
    q100_data.head.own = &q100_iid_data;
    q100_data.persist = persist;
    return &q100_data;
}

/* The calls the data object took since the last print, a "dlog" line each. */
static void q100_data_print(const char *step)
{
    DWORD index;

    for (index = 0; index < q100_data.logged; index++) {
        const Q100Call *call = &q100_data.log[index];
        char kind[2];

        kind[0] = call->kind;
        kind[1] = '\0';
        probe_start("dlog");
        probe_str("s", step);
        probe_u32("i", index);
        probe_str("k", kind);
        if (call->kind == 'n') {
            probe_u32("ask", call->tymed);
            probe_s32("got", call->answer);
        } else {
            q100_cf_field("cf", call->cf);
            probe_u32("ty", call->tymed);
            probe_hex("hr", (DWORD) call->answer);
        }
        probe_end();
    }
    probe_start("dsum");
    probe_str("s", step);
    probe_u32("n", q100_data.logged);
    probe_s32("refs", q100_data.head.refs);
    probe_u32("qi", q100_data.head.asked);
    probe_hex("last", q100_data.head.last);
    probe_end();
    q100_data.logged = 0;
}

/* ---- Q100OLE: init and the task allocator ---------------------------------------------------- */

static void *q100_first_allocator;

/* The allocator's answers to AddRef, Release and Release once CoGetMalloc has taken one. */
static void q100_allocator_counts(const char *when)
{
    void *allocator = NULL;
    Q100Result answer;
    ULONG added = 0;
    ULONG first = 0;
    ULONG second = 0;

    answer = q100_get_malloc(Q100_MEMCTX_TASK, &allocator);
    if (answer == Q100_S_OK && allocator != NULL) {
        added = Q100_TABLE(allocator, Q100MallocTable)->add_ref(allocator);
        first = Q100_TABLE(allocator, Q100MallocTable)->release(allocator);
        second = Q100_TABLE(allocator, Q100MallocTable)->release(allocator);
        if (q100_first_allocator == NULL) {
            q100_first_allocator = allocator;
        }
    }
    probe_start("malloc");
    probe_str("c", when);
    probe_hex("hr", (DWORD) answer);
    probe_s32("ad", (long) added);
    probe_s32("r1", (long) first);
    probe_s32("r2", (long) second);
    probe_u32("same", (DWORD) (allocator != NULL && allocator == q100_first_allocator));
    probe_end();
}

static void q100_init_phase(void)
{
    DWORD cookie;
    Q100Result answer;
    DWORD round;
    static const char *const labels[3] = {"ole1", "ole2", "ole3"};

    q100_phase("init");
    if (q100_ole_initialize == NULL || q100_ole_uninitialize == NULL || q100_get_malloc == NULL) {
        q100_absent("OleInitialize");
        return;
    }
    q100_allocator_counts("pre");
    if (q100_register_class != NULL) {
        cookie = Q100_SENTINEL;
        answer = q100_register_class(&q100_class_multi, &q100_factory_one,
                                     Q100_CLSCTX_INPROC_SERVER, Q100_REGCLS_MULTIPLEUSE, &cookie);
        probe_start("reg");
        probe_str("c", "noinit");
        probe_hex("hr", (DWORD) answer);
        probe_hex("ck", cookie == Q100_SENTINEL ? 0xFFFFFFFFUL : (DWORD) (cookie != 0));
        probe_end();
        if (answer == Q100_S_OK && q100_revoke_class != NULL) {
            q100_revoke_class(cookie);
        }
        answer = q100_register_class(&q100_class_multi, &q100_factory_one,
                                     Q100_CLSCTX_INPROC_SERVER, Q100_REGCLS_MULTIPLEUSE, NULL);
        probe_start("reg");
        probe_str("c", "noinit0");
        probe_hex("hr", (DWORD) answer);
        probe_end();
    }
    for (round = 0; round < 3; round++) {
        answer = q100_ole_initialize(NULL);
        probe_start("init");
        probe_str("c", labels[round]);
        probe_hex("hr", (DWORD) answer);
        probe_end();
    }
    if (q100_co_initialize != NULL && q100_co_uninitialize != NULL) {
        answer = q100_co_initialize(NULL);
        probe_start("init");
        probe_str("c", "co");
        probe_hex("hr", (DWORD) answer);
        probe_end();
        if (answer >= 0) {
            q100_co_uninitialize();
        }
    } else {
        q100_absent("CoInitialize");
    }
    q100_ole_uninitialize();
    q100_ole_uninitialize();
    q100_allocator_counts("post");
}

static void q100_did(const char *label, void *allocator, void *block)
{
    int answer = Q100_TABLE(allocator, Q100MallocTable)->did_alloc(allocator, block);

    probe_start("did");
    probe_str("c", label);
    probe_s32("r", (long) answer);
    probe_end();
}

static void q100_malloc_phase(void)
{
    void *allocator = NULL;
    void *other = (void *) 1;
    Q100Result answer;
    BYTE *own;
    void *heap_block;
    HGLOBAL global;
    void *global_block;
    HANDLE heap;
    void *private_block = NULL;
    ULONG size;

    q100_phase("malloc");
    if (q100_get_malloc == NULL) {
        q100_absent("CoGetMalloc");
        return;
    }
    answer = q100_get_malloc(Q100_MEMCTX_SHARED, &other);
    probe_start("malloc");
    probe_str("c", "ctx2");
    probe_hex("hr", (DWORD) answer);
    probe_str("out", other == NULL ? "null" : other == (void *) 1 ? "kept" : "set");
    probe_end();
    other = (void *) 1;
    answer = q100_get_malloc(0, &other);
    probe_start("malloc");
    probe_str("c", "ctx0");
    probe_hex("hr", (DWORD) answer);
    probe_str("out", other == NULL ? "null" : other == (void *) 1 ? "kept" : "set");
    probe_end();
    if (q100_get_malloc(Q100_MEMCTX_TASK, &allocator) != Q100_S_OK || allocator == NULL) {
        q100_absent("allocator");
        return;
    }
    own = (BYTE *) Q100_TABLE(allocator, Q100MallocTable)->alloc(allocator, 16);
    heap_block = HeapAlloc(GetProcessHeap(), 0, 16);
    global = GlobalAlloc(GMEM_FIXED, 16);
    global_block = global != NULL ? GlobalLock(global) : NULL;
    heap = HeapCreate(0, 4096, 0);
    if (heap != NULL) {
        private_block = HeapAlloc(heap, 0, 16);
    }
    probe_start("didpre");
    probe_u32("own", (DWORD) (own != NULL));
    probe_u32("heap", (DWORD) (heap_block != NULL));
    probe_u32("glob", (DWORD) (global_block != NULL));
    probe_u32("priv", (DWORD) (private_block != NULL));
    probe_end();
    if (own != NULL) {
        q100_did("own", allocator, own);
        q100_did("mid", allocator, own + 4);
    }
    q100_did("null", allocator, NULL);
    q100_did("static", allocator, q100_static_block);
    if (heap_block != NULL) {
        q100_did("heap", allocator, heap_block);
    }
    if (global_block != NULL) {
        q100_did("glob", allocator, global_block);
    }
    if (private_block != NULL) {
        q100_did("priv", allocator, private_block);
    }
    size = own != NULL ? Q100_TABLE(allocator, Q100MallocTable)->get_size(allocator, own) : 0;
    probe_start("size");
    probe_hex("own", size);
    probe_hex("null", Q100_TABLE(allocator, Q100MallocTable)->get_size(allocator, NULL));
    probe_end();
    if (own != NULL) {
        Q100_TABLE(allocator, Q100MallocTable)->free_block(allocator, own);
    }
    if (heap_block != NULL) {
        HeapFree(GetProcessHeap(), 0, heap_block);
    }
    if (global != NULL) {
        GlobalFree(global);
    }
    if (heap != NULL) {
        HeapDestroy(heap);
    }
    q100_release(allocator);
}

/* ---- Q100OLE: GUIDs as text ------------------------------------------------------------------ */

typedef struct Q100StringCase
{
    const char *label;
    const char *text;
} Q100StringCase;

static const Q100StringCase q100_string_cases[] = {
    {"lower", "{05a10001-b7c8-4e7d-8f91-6a2b3c4d5e6f}"},
    {"upper", "{05A10001-B7C8-4E7D-8F91-6A2B3C4D5E6F}"},
    {"tail", "{05A10001-B7C8-4E7D-8F91-6A2B3C4D5E6F}xyz"},
    {"bad2", "{05A10001-B7CZ-4E7D-8F91-6A2B3C4D5E6F}"},
    {"short", "{05A10001-B7C8-4E7D-8F91-6A2B3C4D5E6}"},
    {"empty", ""},
    {"progid", "W95T.NoSuchClass"},
};

static void q100_text_guid_line(const char *tag, const char *label, Q100Result answer,
                                const Q100Guid *got)
{
    probe_start(tag);
    probe_str("c", label);
    probe_hex("hr", (DWORD) answer);
    probe_hex("d1", got->d1);
    probe_hex("d2", got->d2);
    probe_u32("eq", (DWORD) q100_same_guid(got, &q100_class_a));
    probe_u32("zero", (DWORD) q100_same_guid(got, &q100_guid_null));
    probe_end();
}

static void q100_guid_phase(void)
{
    WORD text[48];
    char narrow[48];
    char half[24];
    Q100Guid got;
    Q100Result answer;
    int written;
    DWORD index;

    q100_phase("guid");
    if (q100_string_from_guid == NULL || q100_clsid_from_string == NULL) {
        q100_absent("StringFromGUID2");
        return;
    }
    written = q100_string_from_guid(&q100_class_a, text, 39);
    q100_narrow(narrow, text, sizeof(narrow));
    q100_copy(half, narrow, 20);
    probe_start("g2s");
    probe_u32("cap", 39);
    probe_s32("n", (long) written);
    probe_str("a", half);
    probe_str("b", lstrlenA(narrow) > 19 ? narrow + 19 : "");
    probe_end();
    for (index = 0; index < 48; index++) {
        text[index] = 0xBEEF;
    }
    written = q100_string_from_guid(&q100_class_a, text, 38);
    probe_start("g2s");
    probe_u32("cap", 38);
    probe_s32("n", (long) written);
    probe_u32("kept", (DWORD) (text[0] == 0xBEEF));
    probe_end();
    q100_fill(&got, 0xAA, sizeof(got));
    answer = q100_clsid_from_string(NULL, &got);
    q100_text_guid_line("s2g", "null", answer, &got);
    for (index = 0; index < sizeof(q100_string_cases) / sizeof(q100_string_cases[0]); index++) {
        q100_fill(&got, 0xAA, sizeof(got));
        answer = q100_clsid_from_string(q100_w(q100_string_cases[index].text), &got);
        q100_text_guid_line("s2g", q100_string_cases[index].label, answer, &got);
    }
    if (q100_iid_from_string != NULL) {
        q100_fill(&got, 0xAA, sizeof(got));
        answer = q100_iid_from_string(NULL, &got);
        q100_text_guid_line("i2g", "null", answer, &got);
        q100_fill(&got, 0xAA, sizeof(got));
        answer = q100_iid_from_string(q100_w("W95T.NoSuchClass"), &got);
        q100_text_guid_line("i2g", "progid", answer, &got);
    }
    if (q100_clsid_from_progid != NULL) {
        q100_fill(&got, 0xAA, sizeof(got));
        answer = q100_clsid_from_progid(q100_w(""), &got);
        q100_text_guid_line("p2g", "empty", answer, &got);
    }
}

/* ---- Q100OLE: class objects ------------------------------------------------------------------ */

/* CoRegisterClassObject's answer on a "reg" line; the cookie, 0 when it was refused. */
static DWORD q100_register(const char *label, const Q100Guid *clsid, Q100Factory *factory,
                           DWORD context, DWORD flags)
{
    DWORD cookie = Q100_SENTINEL;
    Q100Result answer = q100_register_class(clsid, factory, context, flags, &cookie);

    probe_start("reg");
    probe_str("c", label);
    probe_hex("hr", (DWORD) answer);
    probe_str("ck", cookie == Q100_SENTINEL ? "kept" : cookie == 0 ? "0" : "set");
    probe_s32("refs", factory->head.refs);
    probe_end();
    return answer == Q100_S_OK && cookie != Q100_SENTINEL ? cookie : 0;
}

static void q100_revoke(const char *label, DWORD cookie, const Q100Factory *factory)
{
    Q100Result answer;

    if (cookie == 0) {
        return;
    }
    answer = q100_revoke_class(cookie);
    probe_start("rev");
    probe_str("c", label);
    probe_hex("hr", (DWORD) answer);
    probe_s32("refs", factory->head.refs);
    probe_end();
}

/* CoGetClassObject's answer, which object came back, and what the factory was asked. */
static void q100_get_class(const char *label, const Q100Guid *clsid, Q100Factory *factory,
                           DWORD context, void *server)
{
    void *got = (void *) 1;
    Q100Result answer;
    const char *which;
    DWORD asked = factory->head.asked;

    answer = q100_get_class_object(clsid, context, server, &q100_iid_factory, &got);
    which = got == NULL                ? "null"
            : got == (void *) 1        ? "kept"
            : got == (void *) factory ? "same"
                                       : "other";
    probe_start("get");
    probe_str("c", label);
    probe_hex("hr", (DWORD) answer);
    probe_str("o", which);
    probe_u32("qi", factory->head.asked - asked);
    probe_hex("last", factory->head.last);
    probe_s32("refs", factory->head.refs);
    probe_end();
    if (answer == Q100_S_OK && got != NULL && got != (void *) 1) {
        q100_release(got);
    }
}

static void q100_class_phase(void)
{
    DWORD cookie;
    DWORD server[4];
    void *made = (void *) 1;
    Q100Result answer;

    q100_phase("class");
    if (q100_register_class == NULL || q100_revoke_class == NULL || q100_get_class_object == NULL) {
        q100_absent("CoRegisterClassObject");
        return;
    }
    cookie = q100_register("single", &q100_class_single, &q100_factory_one,
                           Q100_CLSCTX_INPROC_SERVER, Q100_REGCLS_SINGLEUSE);
    q100_get_class("single1", &q100_class_single, &q100_factory_one, Q100_CLSCTX_INPROC_SERVER,
                   NULL);
    q100_get_class("single2", &q100_class_single, &q100_factory_one, Q100_CLSCTX_INPROC_SERVER,
                   NULL);
    q100_revoke("single", cookie, &q100_factory_one);

    cookie = q100_register("multi", &q100_class_multi, &q100_factory_two, Q100_CLSCTX_LOCAL_SERVER,
                           Q100_REGCLS_MULTIPLEUSE);
    q100_get_class("multi1", &q100_class_multi, &q100_factory_two, Q100_CLSCTX_INPROC_SERVER, NULL);
    q100_get_class("multi2", &q100_class_multi, &q100_factory_two, Q100_CLSCTX_INPROC_SERVER, NULL);
    q100_get_class("multih", &q100_class_multi, &q100_factory_two, Q100_CLSCTX_INPROC_HANDLER,
                   NULL);
    probe_zero(server, sizeof(server));
    q100_get_class("server", &q100_class_multi, &q100_factory_two, Q100_CLSCTX_INPROC_SERVER,
                   server);
    q100_get_class("ctx10", &q100_class_multi, &q100_factory_two, 0x10, NULL);
    if (q100_create_instance != NULL) {
        answer = q100_create_instance(&q100_class_multi, NULL, Q100_CLSCTX_INPROC_SERVER,
                                      &q100_iid_unknown, &made);
        probe_start("make");
        probe_hex("hr", (DWORD) answer);
        probe_str("o", made == NULL                         ? "null"
                       : made == (void *) &q100_made_thing ? "made"
                                                           : "other");
        probe_u32("made", q100_factory_two.made);
        probe_s32("refs", q100_factory_two.head.refs);
        probe_s32("orefs", q100_made_thing.refs);
        probe_end();
        if (answer == Q100_S_OK && made != NULL && made != (void *) 1) {
            q100_release(made);
        }
    }
    q100_revoke("multi", cookie, &q100_factory_two);

    cookie = q100_register("separate", &q100_class_separate, &q100_factory_one,
                           Q100_CLSCTX_LOCAL_SERVER, Q100_REGCLS_MULTI_SEPARATE);
    q100_get_class("separate", &q100_class_separate, &q100_factory_one, Q100_CLSCTX_INPROC_SERVER,
                   NULL);
    q100_revoke("separate", cookie, &q100_factory_one);

    cookie = q100_register("handler", &q100_class_handler, &q100_factory_one,
                           Q100_CLSCTX_INPROC_HANDLER, Q100_REGCLS_MULTIPLEUSE);
    if (cookie != 0) {
        q100_get_class("handler", &q100_class_handler, &q100_factory_one,
                       Q100_CLSCTX_INPROC_HANDLER, NULL);
    }
    q100_revoke("handler", cookie, &q100_factory_one);

    cookie = q100_register("noctx", &q100_class_nothing, &q100_factory_one, 0,
                           Q100_REGCLS_MULTIPLEUSE);
    if (cookie != 0) {
        q100_get_class("noctx", &q100_class_nothing, &q100_factory_one, Q100_CLSCTX_INPROC_SERVER,
                       NULL);
    }
    q100_revoke("noctx", cookie, &q100_factory_one);

    cookie = q100_register("flags3", &q100_class_flags, &q100_factory_one,
                           Q100_CLSCTX_INPROC_SERVER, 3);
    q100_revoke("flags3", cookie, &q100_factory_one);

    answer = q100_revoke_class(0x12345678UL);
    probe_start("rev");
    probe_str("c", "bogus");
    probe_hex("hr", (DWORD) answer);
    probe_end();
}

/* ---- Q100OLE: CoLoadLibrary and CoLockObjectExternal ----------------------------------------- */

static void q100_lib_phase(void)
{
    HMODULE before;
    HINSTANCE loaded;
    HMODULE after_load;
    HMODULE after_unused;
    HMODULE after_free;

    q100_phase("lib");
    if (q100_load_library == NULL || q100_free_unused == NULL) {
        q100_absent("CoLoadLibrary");
        return;
    }
    before = GetModuleHandleA("COMDLG32.DLL");
    loaded = q100_load_library(q100_w("COMDLG32.DLL"), TRUE);
    after_load = GetModuleHandleA("COMDLG32.DLL");
    q100_free_unused();
    after_unused = GetModuleHandleA("COMDLG32.DLL");
    if (loaded != NULL) {
        FreeLibrary(loaded);
    }
    after_free = GetModuleHandleA("COMDLG32.DLL");
    probe_start("lib");
    probe_u32("pre", (DWORD) (before != NULL));
    probe_u32("h", (DWORD) (loaded != NULL));
    probe_u32("same", (DWORD) (loaded != NULL && (HMODULE) loaded == after_load));
    probe_u32("stay", (DWORD) (after_unused != NULL));
    probe_u32("gone", (DWORD) (after_free == NULL));
    probe_end();
}

static void q100_lock_line(const char *label, Q100Result answer)
{
    probe_start("lock");
    probe_str("c", label);
    probe_hex("hr", (DWORD) answer);
    probe_s32("refs", q100_thing_one.refs);
    probe_u32("qi", q100_thing_one.asked);
    probe_hex("last", q100_thing_one.last);
    probe_end();
}

static void q100_lock_phase(void)
{
    q100_phase("lock");
    if (q100_lock_external == NULL) {
        q100_absent("CoLockObjectExternal");
        return;
    }
    q100_lock_line("un0", q100_lock_external(&q100_thing_one, FALSE, TRUE));
    q100_lock_line("lock", q100_lock_external(&q100_thing_one, TRUE, TRUE));
    q100_lock_line("un1", q100_lock_external(&q100_thing_one, FALSE, TRUE));
    q100_lock_line("un2", q100_lock_external(&q100_thing_one, FALSE, TRUE));
    q100_lock_line("null", q100_lock_external(NULL, TRUE, TRUE));
}

/* ---- Q100OLE: streams on Global memory ------------------------------------------------------- */

static Q100Pair q100_pair(DWORD low, DWORD high)
{
    Q100Pair pair;

    pair.low = low;
    pair.high = high;
    return pair;
}

/* A stream's Stat and its block's GlobalSize on a "strm" line. */
static void q100_stream_line(const char *label, void *stream, Q100Result answer)
{
    Q100Stat stat;
    HGLOBAL block = NULL;
    Q100Result got;

    probe_zero(&stat, sizeof(stat));
    got = Q100_TABLE(stream, Q100StreamTable)->stat(stream, &stat, Q100_STATFLAG_DEFAULT);
    if (q100_global_of_stream != NULL) {
        q100_global_of_stream(stream, &block);
    }
    probe_start("strm");
    probe_str("c", label);
    probe_hex("hr", (DWORD) answer);
    probe_hex("st", (DWORD) got);
    probe_u32("sz", stat.size.low);
    probe_u32("szh", stat.size.high);
    probe_u32("gsz", block != NULL ? GlobalSize(block) : 0xFFFFFFFFUL);
    probe_u32("ty", stat.type);
    probe_str("nm", stat.name == NULL ? "null" : "set");
    probe_end();
    if (stat.name != NULL && q100_task_free != NULL) {
        q100_task_free(stat.name);
    }
}

static DWORD q100_tell(void *stream)
{
    Q100Pair at;

    at.low = 0xFFFFFFFFUL;
    at.high = 0xFFFFFFFFUL;
    Q100_TABLE(stream, Q100StreamTable)->seek(stream, q100_pair(0, 0), Q100_SEEK_CUR, &at);
    return at.low;
}

static void q100_seek_line(const char *label, void *stream, Q100Pair move, DWORD origin)
{
    Q100Pair at;
    Q100Result answer;

    at.low = 0xEEEEEEEEUL;
    at.high = 0xEEEEEEEEUL;
    answer = Q100_TABLE(stream, Q100StreamTable)->seek(stream, move, origin, &at);
    probe_start("seek");
    probe_str("c", label);
    probe_hex("hr", (DWORD) answer);
    probe_hex("at", at.low);
    probe_hex("ath", at.high);
    probe_u32("pos", q100_tell(stream));
    probe_end();
}

static void q100_stream_phase(void)
{
    void *stream = NULL;
    void *clone = NULL;
    Q100Result answer;
    ULONG done = 0;
    DWORD before;
    HGLOBAL given;

    q100_phase("stream");
    if (q100_stream_on_global == NULL) {
        q100_absent("CreateStreamOnHGlobal");
        return;
    }
    answer = q100_stream_on_global(NULL, TRUE, &stream);
    if (answer != Q100_S_OK || stream == NULL) {
        probe_start("strm");
        probe_str("c", "new");
        probe_hex("hr", (DWORD) answer);
        probe_end();
        return;
    }
    q100_stream_line("new", stream, answer);
    answer = Q100_TABLE(stream, Q100StreamTable)->write(stream, "0123456789", 10, &done);
    q100_stream_line("w10", stream, answer);
    answer = Q100_TABLE(stream, Q100StreamTable)->set_size(stream, q100_pair(3, 0));
    q100_stream_line("set3", stream, answer);
    answer = Q100_TABLE(stream, Q100StreamTable)->set_size(stream, q100_pair(5, 1));
    q100_stream_line("set5h", stream, answer);

    Q100_TABLE(stream, Q100StreamTable)->seek(stream, q100_pair(2, 0), Q100_SEEK_SET, NULL);
    before = q100_tell(stream);
    answer = Q100_TABLE(stream, Q100StreamTable)->clone(stream, &clone);
    probe_start("clone");
    probe_hex("hr", (DWORD) answer);
    probe_u32("pos", before);
    probe_u32("cpos", clone != NULL ? q100_tell(clone) : 0xFFFFFFFFUL);
    if (clone != NULL) {
        Q100_TABLE(clone, Q100StreamTable)->seek(clone, q100_pair(0, 0), Q100_SEEK_SET, NULL);
    }
    probe_u32("after", q100_tell(stream));
    probe_u32("cnow", clone != NULL ? q100_tell(clone) : 0xFFFFFFFFUL);
    probe_end();
    q100_release(clone);

    q100_seek_line("neg", stream, q100_pair(0xFFFFFFFFUL, 0xFFFFFFFFUL), Q100_SEEK_SET);
    q100_seek_line("origin3", stream, q100_pair(0, 0), 3);
    q100_seek_line("before", stream, q100_pair((DWORD) -100L, 0xFFFFFFFFUL), Q100_SEEK_CUR);
    q100_seek_line("past", stream, q100_pair(100, 0), Q100_SEEK_SET);
    answer = Q100_TABLE(stream, Q100StreamTable)->write(stream, "ab", 2, &done);
    q100_stream_line("w102", stream, answer);
    answer = Q100_TABLE(stream, Q100StreamTable)->stat(stream, NULL, Q100_STATFLAG_DEFAULT);
    probe_start("strm");
    probe_str("c", "statnull");
    probe_hex("hr", (DWORD) answer);
    probe_end();
    answer = Q100_TABLE(stream, Q100StreamTable)
                 ->lock_region(stream, q100_pair(0, 0), q100_pair(1, 0), 1);
    probe_start("strm");
    probe_str("c", "lock");
    probe_hex("hr", (DWORD) answer);
    probe_end();
    q100_release(stream);

    given = GlobalAlloc(GMEM_MOVEABLE, 7);
    stream = NULL;
    answer = given != NULL ? q100_stream_on_global(given, FALSE, &stream) : (LONG) 0x8007000EUL;
    if (answer == Q100_S_OK && stream != NULL) {
        q100_stream_line("given7", stream, answer);
        q100_release(stream);
    } else {
        probe_start("strm");
        probe_str("c", "given7");
        probe_hex("hr", (DWORD) answer);
        probe_end();
    }
    if (given != NULL) {
        GlobalFree(given);
    }
}

/* ---- Q100OLE: storages on lock bytes --------------------------------------------------------- */

/* E acute, t, e acute: case folding from A to Z alone leaves it as it is. */
static const WORD q100_name_accent[4] = {0x00E9, 't', 0x00E9, 0};
static const WORD q100_name_accent_upper[4] = {0x00C9, 'T', 0x00C9, 0};

typedef struct Q100Element
{
    const char *name;
    int storage;
    DWORD size;
} Q100Element;

/* Made in this order; Windows 95 is said to list them by length, then by their capitals. */
static const Q100Element q100_elements[] = {
    {"Zeta", 0, 5}, {"beta", 0, 6}, {"Alfa", 0, 7}, {"b", 0, 1},
    {"Gamma2", 1, 0}, {"a_c", 0, 2}, {"abc", 0, 3}, {NULL, 0, 4},
};

static const WORD *q100_element_name(const Q100Element *element)
{
    return element->name != NULL ? q100_w(element->name) : q100_name_accent;
}

static void q100_stat_line(const char *tag, const char *label, Q100Result answer,
                           const Q100Stat *stat)
{
    probe_start(tag);
    probe_str("c", label);
    probe_hex("hr", (DWORD) answer);
    q100_wide_field("nm", stat->name);
    probe_u32("ty", stat->type);
    probe_u32("sz", stat->size.low);
    probe_hex("md", stat->mode);
    probe_u32("t0", (DWORD) (stat->mtime.dwLowDateTime == 0 && stat->mtime.dwHighDateTime == 0 &&
                             stat->ctime.dwLowDateTime == 0 && stat->ctime.dwHighDateTime == 0 &&
                             stat->atime.dwLowDateTime == 0 && stat->atime.dwHighDateTime == 0));
    probe_u32("cls", (DWORD) q100_same_guid(&stat->clsid, &q100_class_a));
    probe_end();
}

static void q100_free_stat(Q100Stat *stat)
{
    if (stat->name != NULL && q100_task_free != NULL) {
        q100_task_free(stat->name);
    }
    stat->name = NULL;
}

/* A stream's Stat after it was made or opened with @p mode. */
static void q100_stream_mode(void *storage, const char *label, int create, DWORD mode)
{
    void *stream = NULL;
    Q100Stat stat;
    Q100Result answer;

    probe_zero(&stat, sizeof(stat));
    if (create) {
        answer = Q100_TABLE(storage, Q100StorageTable)
                     ->create_stream(storage, q100_w("Mode1"), mode, 0, 0, &stream);
    } else {
        answer = Q100_TABLE(storage, Q100StorageTable)
                     ->open_stream(storage, q100_w("Mode1"), NULL, mode, 0, &stream);
    }
    if (answer == Q100_S_OK && stream != NULL) {
        answer = Q100_TABLE(stream, Q100StreamTable)->stat(stream, &stat, Q100_STATFLAG_DEFAULT);
    }
    q100_stat_line("smode", label, answer, &stat);
    q100_free_stat(&stat);
    q100_release(stream);
}

static void q100_element_lines(void *storage, const char *label)
{
    void *list = NULL;
    Q100Stat stat;
    Q100Result answer;
    ULONG fetched;
    DWORD index;

    answer = Q100_TABLE(storage, Q100StorageTable)->enum_elements(storage, 0, NULL, 0, &list);
    probe_start("enum");
    probe_str("c", label);
    probe_hex("hr", (DWORD) answer);
    probe_end();
    if (answer != Q100_S_OK || list == NULL) {
        return;
    }
    for (index = 0; index < Q100_ELEMENTS_MAX; index++) {
        probe_zero(&stat, sizeof(stat));
        fetched = 0xFFFFFFFFUL;
        answer = Q100_TABLE(list, Q100EnumTable)->next(list, 1, &stat, &fetched);
        probe_start("elem");
        probe_str("c", label);
        probe_u32("i", index);
        probe_hex("hr", (DWORD) answer);
        probe_s32("got", (long) fetched);
        if (answer == Q100_S_OK) {
            q100_wide_field("nm", stat.name);
            probe_hex("c0", stat.name != NULL ? stat.name[0] : 0);
            probe_u32("ty", stat.type);
            probe_u32("sz", stat.size.low);
        }
        probe_end();
        q100_free_stat(&stat);
        if (answer != Q100_S_OK) {
            break;
        }
    }
    q100_release(list);
}

static void q100_name_line(void *storage, const char *label, const WORD *name, DWORD mode)
{
    void *stream = NULL;
    Q100Result answer = Q100_TABLE(storage, Q100StorageTable)
                            ->create_stream(storage, name, mode, 0, 0, &stream);

    probe_start("name");
    probe_str("c", label);
    probe_hex("hr", (DWORD) answer);
    probe_str("o", stream == NULL ? "null" : "set");
    probe_end();
    q100_release(stream);
}

static void q100_storage_phase(void)
{
    void *bytes = NULL;
    void *other_bytes = NULL;
    void *storage = NULL;
    void *other = NULL;
    void *element;
    Q100Stat stat;
    Q100Result answer;
    HGLOBAL block = NULL;
    ULONG done;
    DWORD index;
    const DWORD create = Q100_STGM_CREATE | Q100_STGM_READWRITE | Q100_STGM_SHARE_EXCLUSIVE;
    static const char long_name[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ012345";

    q100_phase("storage");
    if (q100_bytes_on_global == NULL || q100_make_docfile == NULL || q100_open_docfile == NULL ||
        q100_is_storage == NULL) {
        q100_absent("StgCreateDocfileOnILockBytes");
        return;
    }
    answer = q100_bytes_on_global(NULL, TRUE, &bytes);
    if (answer != Q100_S_OK || bytes == NULL) {
        probe_start("lkb");
        probe_hex("hr", (DWORD) answer);
        probe_end();
        return;
    }
    probe_start("lkb");
    probe_str("c", "empty");
    probe_hex("is", (DWORD) q100_is_storage(bytes));
    answer = q100_open_docfile(bytes, NULL, Q100_STGM_READ | Q100_STGM_SHARE_EXCLUSIVE, NULL, 0,
                               &other);
    probe_hex("open", (DWORD) answer);
    probe_end();
    q100_release(other);
    other = NULL;
    if (q100_bytes_on_global(NULL, TRUE, &other_bytes) == Q100_S_OK && other_bytes != NULL) {
        answer = q100_make_docfile(other_bytes, Q100_STGM_READWRITE | Q100_STGM_SHARE_EXCLUSIVE, 0,
                                   &other);
        probe_start("lkb");
        probe_str("c", "nocreate");
        probe_hex("hr", (DWORD) answer);
        probe_str("o", other == NULL ? "null" : "set");
        probe_end();
        q100_release(other);
        other = NULL;
        q100_release(other_bytes);
    }
    answer = q100_make_docfile(bytes, create, 0, &storage);
    if (answer != Q100_S_OK || storage == NULL) {
        probe_start("lkb");
        probe_str("c", "create");
        probe_hex("hr", (DWORD) answer);
        probe_end();
        q100_release(bytes);
        return;
    }
    probe_zero(&stat, sizeof(stat));
    answer = Q100_TABLE(storage, Q100StorageTable)->stat(storage, &stat, Q100_STATFLAG_DEFAULT);
    q100_stat_line("root", "made", answer, &stat);
    q100_free_stat(&stat);
    if (q100_write_class != NULL) {
        q100_write_class(storage, &q100_class_a);
    }
    for (index = 0; index < sizeof(q100_elements) / sizeof(q100_elements[0]); index++) {
        const Q100Element *made = &q100_elements[index];

        element = NULL;
        if (made->storage) {
            answer = Q100_TABLE(storage, Q100StorageTable)
                         ->create_storage(storage, q100_element_name(made), create, 0, 0, &element);
        } else {
            answer = Q100_TABLE(storage, Q100StorageTable)
                         ->create_stream(storage, q100_element_name(made), create, 0, 0, &element);
            if (answer == Q100_S_OK && element != NULL) {
                Q100_TABLE(element, Q100StreamTable)->write(element, "abcdefgh", made->size, &done);
            }
        }
        probe_start("made");
        probe_u32("i", index);
        probe_hex("hr", (DWORD) answer);
        probe_end();
        q100_release(element);
    }
    q100_element_lines(storage, "order");

    element = NULL;
    answer = Q100_TABLE(storage, Q100StorageTable)
                 ->open_stream(storage, q100_w("BETA"), NULL,
                               Q100_STGM_READ | Q100_STGM_SHARE_EXCLUSIVE, 0, &element);
    probe_start("case");
    probe_str("c", "BETA");
    probe_hex("hr", (DWORD) answer);
    probe_end();
    q100_release(element);
    element = NULL;
    answer = Q100_TABLE(storage, Q100StorageTable)
                 ->open_stream(storage, q100_name_accent_upper, NULL,
                               Q100_STGM_READ | Q100_STGM_SHARE_EXCLUSIVE, 0, &element);
    probe_start("case");
    probe_str("c", "ETE");
    probe_hex("hr", (DWORD) answer);
    probe_end();
    q100_release(element);
    q100_name_line(storage, "ALFA", q100_w("ALFA"),
                   Q100_STGM_READWRITE | Q100_STGM_SHARE_EXCLUSIVE);

    q100_stream_mode(storage, "create", 1, create);
    q100_stream_mode(storage, "read", 0, Q100_STGM_READ | Q100_STGM_SHARE_EXCLUSIVE);
    q100_stream_mode(storage, "rw", 0, Q100_STGM_READWRITE | Q100_STGM_SHARE_EXCLUSIVE);

    q100_name_line(storage, "long", q100_w(long_name), create);
    q100_name_line(storage, "bang", q100_w("Q!1"), create);
    q100_element_lines(storage, "after");

    probe_zero(&stat, sizeof(stat));
    answer = Q100_TABLE(storage, Q100StorageTable)->stat(storage, &stat, Q100_STATFLAG_DEFAULT);
    q100_stat_line("root", "full", answer, &stat);
    q100_free_stat(&stat);
    Q100_TABLE(storage, Q100StorageTable)->commit(storage, 0);
    q100_release(storage);

    if (q100_global_of_bytes != NULL) {
        q100_global_of_bytes(bytes, &block);
    }
    probe_start("lkb");
    probe_str("c", "after");
    probe_u32("gsz", block != NULL ? GlobalSize(block) : 0xFFFFFFFFUL);
    if (block != NULL && GlobalSize(block) >= 8) {
        BYTE *held = (BYTE *) GlobalLock(block);

        if (held != NULL) {
            q100_hex_fields(held, 8);
            GlobalUnlock(block);
        }
    }
    probe_end();
    other = NULL;
    answer = q100_open_docfile(bytes, NULL, Q100_STGM_READ | Q100_STGM_SHARE_EXCLUSIVE, NULL, 0,
                               &other);
    probe_start("lkb");
    probe_str("c", "reopen");
    probe_hex("is", (DWORD) q100_is_storage(bytes));
    probe_hex("hr", (DWORD) answer);
    probe_end();
    if (answer == Q100_S_OK && other != NULL) {
        q100_element_lines(other, "reopen");
    }
    q100_release(other);
    q100_release(bytes);
}

/* ---- Q100OLE: what OLE keeps in a storage about its object ----------------------------------- */

/* A stream of @p storage read whole into q100_bytes: its size, 0xFFFFFFFF when it is not there. */
static DWORD q100_read_stream(void *storage, const WORD *name, Q100Result *answer)
{
    void *stream = NULL;
    ULONG done = 0;

    *answer = Q100_TABLE(storage, Q100StorageTable)
                  ->open_stream(storage, name, NULL, Q100_STGM_READ | Q100_STGM_SHARE_EXCLUSIVE, 0,
                                &stream);
    if (*answer != Q100_S_OK || stream == NULL) {
        return 0xFFFFFFFFUL;
    }
    Q100_TABLE(stream, Q100StreamTable)->read(stream, q100_bytes, sizeof(q100_bytes), &done);
    q100_release(stream);
    return done;
}

static void q100_compobj_case(const char *label, UINT cf, const char *user_type)
{
    static const WORD compobj[9] = {1, 'C', 'o', 'm', 'p', 'O', 'b', 'j', 0};
    static const WORD ole[5] = {1, 'O', 'l', 'e', 0};
    void *bytes = NULL;
    void *storage = NULL;
    Q100Result answer;
    Q100Result read_answer;
    DWORD size;
    UINT cf_read = 0xFFFF;
    WORD *type_read = NULL;
    const DWORD create = Q100_STGM_CREATE | Q100_STGM_READWRITE | Q100_STGM_SHARE_EXCLUSIVE;

    if (q100_bytes_on_global(NULL, TRUE, &bytes) != Q100_S_OK || bytes == NULL) {
        return;
    }
    if (q100_make_docfile(bytes, create, 0, &storage) != Q100_S_OK || storage == NULL) {
        q100_release(bytes);
        return;
    }
    if (q100_write_class != NULL) {
        q100_write_class(storage, &q100_class_a);
    }
    answer = q100_write_fmt(storage, cf, q100_w(user_type));
    size = q100_read_stream(storage, compobj, &read_answer);
    probe_start("cobj");
    probe_str("c", label);
    probe_hex("hr", (DWORD) answer);
    probe_hex("open", (DWORD) read_answer);
    probe_u32("sz", size);
    probe_hex("crc", size != 0xFFFFFFFFUL ? probe_crc32(0, q100_bytes, size) : 0);
    probe_end();
    if (size != 0xFFFFFFFFUL) {
        q100_dump(label, q100_bytes, size);
    }
    if (q100_read_fmt != NULL) {
        answer = q100_read_fmt(storage, &cf_read, &type_read);
        probe_start("rfmt");
        probe_str("c", label);
        probe_hex("hr", (DWORD) answer);
        probe_u32("same", (DWORD) (cf_read == cf));
        q100_wide_field("t", type_read);
        probe_end();
        if (type_read != NULL && q100_task_free != NULL) {
            q100_task_free(type_read);
        }
    }
    if (q100_set_convert != NULL && q100_get_convert != NULL) {
        answer = q100_set_convert(storage, TRUE);
        size = q100_read_stream(storage, ole, &read_answer);
        probe_start("conv");
        probe_str("c", label);
        probe_hex("hr", (DWORD) answer);
        probe_hex("get", (DWORD) q100_get_convert(storage));
        probe_u32("sz", size);
        probe_end();
        if (size != 0xFFFFFFFFUL) {
            q100_dump("ole", q100_bytes, size);
        }
        answer = q100_set_convert(storage, FALSE);
        probe_start("conv");
        probe_str("c", "off");
        probe_hex("hr", (DWORD) answer);
        probe_hex("get", (DWORD) q100_get_convert(storage));
        probe_end();
    }
    q100_release(storage);
    q100_release(bytes);
}

static void q100_compobj_phase(void)
{
    q100_phase("compobj");
    if (q100_bytes_on_global == NULL || q100_make_docfile == NULL || q100_write_fmt == NULL) {
        q100_absent("WriteFmtUserTypeStg");
        return;
    }
    q100_cf_format = RegisterClipboardFormatA("Q100 Format");
    q100_compobj_case("cobj1", q100_cf_format, "Q100 Object");
    q100_compobj_case("cobj2", CF_METAFILEPICT, "Q100 Picture");
}

/* ---- Q100OLE: advise holders ----------------------------------------------------------------- */

static void q100_advise_phase(void)
{
    void *holder = NULL;
    void *list = NULL;
    Q100Format text;
    Q100Format bitmap;
    Q100StatData data;
    DWORD first = 0;
    DWORD second = 0;
    DWORD round;
    ULONG fetched;
    Q100Result answer;
    Q100Data *object = q100_data_new(0);

    q100_phase("advise");
    if (q100_make_data_holder == NULL || q100_make_ole_holder == NULL) {
        q100_absent("CreateDataAdviseHolder");
        return;
    }
    q100_data_offer(object, CF_TEXT, Q100_TYMED_HGLOBAL);
    q100_move(&text, &object->formats[0], sizeof(text));
    q100_move(&bitmap, &text, sizeof(bitmap));
    bitmap.cf = CF_BITMAP;
    bitmap.tymed = Q100_TYMED_GDI;
    answer = q100_make_data_holder(&holder);
    if (answer != Q100_S_OK || holder == NULL) {
        probe_start("adv");
        probe_str("c", "make");
        probe_hex("hr", (DWORD) answer);
        probe_end();
        return;
    }
    answer = Q100_TABLE(holder, Q100DataHolderTable)
                 ->advise(holder, object, &text, 0, &q100_sink, &first);
    probe_start("adv");
    probe_str("c", "one");
    probe_hex("hr", (DWORD) answer);
    probe_u32("conn", first);
    probe_end();
    answer = Q100_TABLE(holder, Q100DataHolderTable)
                 ->advise(holder, object, &bitmap, Q100_ADVF_NODATA, &q100_sink, &second);
    probe_start("adv");
    probe_str("c", "two");
    probe_hex("hr", (DWORD) answer);
    probe_u32("conn", second);
    probe_s32("sink", q100_sink.head.refs);
    probe_end();
    answer = Q100_TABLE(holder, Q100DataHolderTable)->enum_advise(holder, &list);
    probe_start("adv");
    probe_str("c", "enum");
    probe_hex("hr", (DWORD) answer);
    probe_str("e", list == NULL ? "null" : "set");
    probe_end();
    for (round = 0; list != NULL && round < 3; round++) {
        probe_zero(&data, sizeof(data));
        fetched = 0xFFFFFFFFUL;
        answer = Q100_TABLE(list, Q100EnumTable)->next(list, 1, &data, &fetched);
        probe_start("advi");
        probe_u32("i", round);
        probe_hex("hr", (DWORD) answer);
        probe_s32("got", (long) fetched);
        probe_u32("advf", data.advf);
        probe_u32("cf", data.format.cf);
        probe_u32("ty", data.format.tymed);
        probe_u32("conn", data.connection);
        probe_str("sink", data.sink == NULL ? "null" : data.sink == (void *) &q100_sink ? "own"
                                                                                       : "other");
        probe_s32("refs", q100_sink.head.refs);
        probe_end();
        if (data.sink != NULL) {
            q100_release(data.sink);
        }
        if (data.format.device != NULL && q100_task_free != NULL) {
            q100_task_free(data.format.device);
        }
    }
    q100_release(list);
    answer = Q100_TABLE(holder, Q100DataHolderTable)->enum_advise(holder, NULL);
    probe_start("adv");
    probe_str("c", "enumnull");
    probe_hex("hr", (DWORD) answer);
    probe_end();
    Q100_TABLE(holder, Q100DataHolderTable)->unadvise(holder, first);
    Q100_TABLE(holder, Q100DataHolderTable)->unadvise(holder, second);
    probe_start("adv");
    probe_str("c", "gone");
    probe_u32("left", q100_release(holder));
    probe_s32("sink", q100_sink.head.refs);
    probe_u32("gets", object->gets);
    probe_end();

    holder = NULL;
    list = (void *) 1;
    answer = q100_make_ole_holder(&holder);
    if (answer != Q100_S_OK || holder == NULL) {
        probe_start("oadv");
        probe_str("c", "make");
        probe_hex("hr", (DWORD) answer);
        probe_end();
        return;
    }
    Q100_TABLE(holder, Q100OleHolderTable)->advise(holder, &q100_sink, &first);
    answer = Q100_TABLE(holder, Q100OleHolderTable)->enum_advise(holder, &list);
    probe_start("oadv");
    probe_str("c", "enum");
    probe_hex("hr", (DWORD) answer);
    probe_str("e", list == NULL ? "null" : list == (void *) 1 ? "kept" : "set");
    probe_end();
    if (answer == Q100_S_OK && list != NULL && list != (void *) 1) {
        q100_release(list);
    }
    answer = Q100_TABLE(holder, Q100OleHolderTable)->enum_advise(holder, NULL);
    probe_start("oadv");
    probe_str("c", "enumnull");
    probe_hex("hr", (DWORD) answer);
    probe_end();
    Q100_TABLE(holder, Q100OleHolderTable)->unadvise(holder, first);
    q100_release(holder);
    probe_start("oadv");
    probe_str("c", "gone");
    probe_s32("sink", q100_sink.head.refs);
    probe_end();
}

/* ---- Q100OLE: monikers and the running object table ------------------------------------------ */

static DWORD q100_moniker_kind(void *moniker)
{
    DWORD kind = 0xFFFFFFFFUL;

    Q100_TABLE(moniker, Q100MonikerTable)->is_system_moniker(moniker, &kind);
    return kind;
}

static void q100_parts(void *composite, BOOL forward, const char *label)
{
    void *list = NULL;
    void *part;
    ULONG fetched;
    DWORD round;
    Q100Result answer =
        Q100_TABLE(composite, Q100MonikerTable)->enum_parts(composite, forward, &list);

    probe_start("menum");
    probe_str("c", label);
    probe_hex("hr", (DWORD) answer);
    probe_str("e", list == NULL ? "null" : "set");
    probe_end();
    for (round = 0; answer == Q100_S_OK && list != NULL && round < 4; round++) {
        part = NULL;
        fetched = 0xFFFFFFFFUL;
        answer = Q100_TABLE(list, Q100EnumTable)->next(list, 1, &part, &fetched);
        probe_start("mpart");
        probe_str("c", label);
        probe_u32("i", round);
        probe_hex("hr", (DWORD) answer);
        probe_s32("got", (long) fetched);
        probe_hex("kind", part != NULL ? q100_moniker_kind(part) : 0xFFFFFFFFUL);
        probe_end();
        q100_release(part);
    }
    q100_release(list);
}

static void q100_moniker_phase(void)
{
    void *file = NULL;
    void *item = NULL;
    void *composite = NULL;
    void *list = (void *) 1;
    void *stream = NULL;
    Q100Result answer;
    Q100Stat stat;
    ULONG done = 0;

    q100_phase("moniker");
    if (q100_file_moniker == NULL || q100_item_moniker == NULL || q100_composite == NULL) {
        q100_absent("CreateFileMoniker");
        return;
    }
    q100_file_moniker(q100_w("C:\\W95T\\Q100OLE.TXT"), &file);
    q100_item_moniker(q100_w("!"), q100_w("Q100"), &item);
    if (file == NULL || item == NULL) {
        q100_absent("moniker");
        q100_release(file);
        q100_release(item);
        return;
    }
    answer = q100_composite(file, item, &composite);
    probe_start("mk");
    probe_hex("hr", (DWORD) answer);
    probe_hex("file", q100_moniker_kind(file));
    probe_hex("item", q100_moniker_kind(item));
    probe_hex("comp", composite != NULL ? q100_moniker_kind(composite) : 0xFFFFFFFFUL);
    probe_end();
    answer = Q100_TABLE(file, Q100MonikerTable)->enum_parts(file, TRUE, &list);
    probe_start("menum");
    probe_str("c", "file");
    probe_hex("hr", (DWORD) answer);
    probe_str("e", list == NULL ? "null" : list == (void *) 1 ? "kept" : "set");
    probe_end();
    if (answer == Q100_S_OK && list != NULL && list != (void *) 1) {
        q100_release(list);
    }
    answer = Q100_TABLE(file, Q100MonikerTable)->enum_parts(file, TRUE, NULL);
    probe_start("menum");
    probe_str("c", "filenull");
    probe_hex("hr", (DWORD) answer);
    probe_end();
    if (composite != NULL) {
        q100_parts(composite, TRUE, "fwd");
        q100_parts(composite, FALSE, "back");
    }
    if (q100_stream_on_global != NULL && q100_stream_on_global(NULL, TRUE, &stream) == Q100_S_OK &&
        stream != NULL) {
        answer = Q100_TABLE(file, Q100MonikerTable)->save(file, stream, TRUE);
        probe_zero(&stat, sizeof(stat));
        Q100_TABLE(stream, Q100StreamTable)->stat(stream, &stat, 1);
        Q100_TABLE(stream, Q100StreamTable)->seek(stream, q100_pair(0, 0), Q100_SEEK_SET, NULL);
        if (stat.size.low <= sizeof(q100_bytes)) {
            Q100_TABLE(stream, Q100StreamTable)->read(stream, q100_bytes, stat.size.low, &done);
        }
        probe_start("msave");
        probe_hex("hr", (DWORD) answer);
        probe_u32("sz", stat.size.low);
        probe_end();
        q100_dump("msave", q100_bytes, done);
        q100_release(stream);
    }
    q100_release(composite);
    q100_release(item);
    q100_release(file);
}

static const char *q100_which(void *object)
{
    if (object == NULL) {
        return "null";
    }
    if (object == (void *) &q100_thing_one) {
        return "one";
    }
    if (object == (void *) &q100_thing_two) {
        return "two";
    }
    return object == (void *) 1 ? "kept" : "other";
}

static void q100_rot_object(void *table, void *name, const char *label)
{
    void *object = (void *) 1;
    Q100Result answer = Q100_TABLE(table, Q100TableTable)->get_object(table, name, &object);
    Q100Result running = Q100_TABLE(table, Q100TableTable)->is_running(table, name);

    probe_start("rotget");
    probe_str("c", label);
    probe_hex("hr", (DWORD) answer);
    probe_str("o", q100_which(object));
    probe_hex("run", (DWORD) running);
    probe_end();
    if (answer == Q100_S_OK && object != NULL && object != (void *) 1) {
        q100_release(object);
    }
}

static void q100_rot_phase(void)
{
    void *table = NULL;
    void *again = NULL;
    void *first_name = NULL;
    void *second_name = NULL;
    DWORD first = 0;
    DWORD second = 0;
    DWORD third = 0;
    ULONG added = 0;
    ULONG let_go = 0;
    Q100Result answer;
    Q100Result answer2;

    q100_phase("rot");
    if (q100_running_table == NULL || q100_file_moniker == NULL) {
        q100_absent("GetRunningObjectTable");
        return;
    }
    answer = q100_running_table(0, &table);
    answer2 = q100_running_table(0, &again);
    if (table != NULL) {
        added = Q100_TABLE(table, Q100TableTable)->add_ref(table);
        let_go = Q100_TABLE(table, Q100TableTable)->release(table);
    }
    probe_start("rot");
    probe_hex("hr", (DWORD) answer);
    probe_u32("same", (DWORD) (table != NULL && table == again));
    probe_u32("ad", added);
    probe_u32("rl", let_go);
    probe_end();
    if (answer2 == Q100_S_OK && again != NULL) {
        q100_release(again);
    }
    if (answer != Q100_S_OK || table == NULL) {
        return;
    }
    q100_file_moniker(q100_w("C:\\W95T\\Q100ROT.TXT"), &first_name);
    q100_file_moniker(q100_w("C:\\W95T\\Q100ROT.TXT"), &second_name);
    if (first_name == NULL || second_name == NULL) {
        q100_absent("moniker");
    } else {
        answer = Q100_TABLE(table, Q100TableTable)
                     ->register_object(table, 0, &q100_thing_one, first_name, &first);
        probe_start("rotreg");
        probe_str("c", "first");
        probe_hex("hr", (DWORD) answer);
        probe_u32("ck", (DWORD) (first != 0));
        probe_s32("refs", q100_thing_one.refs);
        probe_u32("qi", q100_thing_one.asked);
        probe_end();
        answer = Q100_TABLE(table, Q100TableTable)
                     ->register_object(table, 0, &q100_thing_two, second_name, &second);
        probe_start("rotreg");
        probe_str("c", "second");
        probe_hex("hr", (DWORD) answer);
        probe_u32("ck", (DWORD) (second != 0));
        probe_u32("diff", (DWORD) (second != first));
        probe_s32("refs", q100_thing_two.refs);
        probe_end();
        q100_rot_object(table, first_name, "both");
        if (second != 0) {
            answer = Q100_TABLE(table, Q100TableTable)->revoke(table, second);
            probe_start("rotrev");
            probe_str("c", "second");
            probe_hex("hr", (DWORD) answer);
            probe_s32("refs", q100_thing_two.refs);
            probe_end();
        }
        q100_rot_object(table, first_name, "one");
        if (first != 0) {
            answer = Q100_TABLE(table, Q100TableTable)->revoke(table, first);
            probe_start("rotrev");
            probe_str("c", "first");
            probe_hex("hr", (DWORD) answer);
            probe_s32("refs", q100_thing_one.refs);
            probe_end();
            q100_rot_object(table, first_name, "none");
            answer = Q100_TABLE(table, Q100TableTable)->revoke(table, first);
            probe_start("rotrev");
            probe_str("c", "again");
            probe_hex("hr", (DWORD) answer);
            probe_end();
        }
        answer = Q100_TABLE(table, Q100TableTable)
                     ->register_object(table, 2, &q100_thing_one, first_name, &third);
        probe_start("rotreg");
        probe_str("c", "flags2");
        probe_hex("hr", (DWORD) answer);
        probe_u32("ck", (DWORD) (third != 0));
        probe_end();
        if (answer >= 0 && third != 0) {
            Q100_TABLE(table, Q100TableTable)->revoke(table, third);
        }
    }
    q100_release(second_name);
    q100_release(first_name);
    q100_release(table);
}

/* ---- Q100OLE: IsAccelerator ------------------------------------------------------------------ */

typedef struct Q100AccelCase
{
    const char *label;
    UINT message;
    WPARAM key;
    LPARAM bits;
    int count;
} Q100AccelCase;

/* The table has five entries (Q100OLE.RC): no key is held down while these run. */
static const Q100AccelCase q100_accel_cases[] = {
    {"a", WM_KEYDOWN, 'A', 0, 5},
    {"sysbit", WM_SYSKEYDOWN, 'B', 0x20000000L, 5},
    {"b", WM_KEYDOWN, 'B', 0, 5},
    {"cmd0", WM_KEYDOWN, 'D', 0, 5},
    {"char", WM_CHAR, 'c', 0, 5},
    {"syschar", WM_SYSCHAR, 'c', 0x20000000L, 5},
    {"miss", WM_KEYDOWN, 'Z', 0, 5},
    {"past", WM_KEYDOWN, 'A', 0, 6},
    {"four", WM_KEYDOWN, 'D', 0, 4},
    {"keyup", WM_KEYUP, 'A', 0, 5},
    {"none", WM_KEYDOWN, 'A', 0, 0},
};

static void q100_accel_phase(void)
{
    HACCEL accel;
    MSG message;
    WORD command;
    BOOL answer;
    DWORD index;

    q100_phase("accel");
    if (q100_is_accelerator == NULL) {
        q100_absent("IsAccelerator");
        return;
    }
    accel = LoadAcceleratorsA(q100_instance, "Q100KEYS");
    probe_start("acct");
    probe_u32("h", (DWORD) (accel != NULL));
    probe_s32("n", accel != NULL ? (long) CopyAcceleratorTableA(accel, NULL, 0) : -1);
    probe_u32("alt", (DWORD) (GetKeyState(VK_MENU) < 0));
    probe_end();
    if (accel == NULL) {
        return;
    }
    for (index = 0; index < sizeof(q100_accel_cases) / sizeof(q100_accel_cases[0]); index++) {
        const Q100AccelCase *item = &q100_accel_cases[index];

        probe_zero(&message, sizeof(message));
        message.message = item->message;
        message.wParam = item->key;
        message.lParam = item->bits;
        command = 0xBEEF;
        answer = q100_is_accelerator(accel, item->count, &message, &command);
        probe_start("acc");
        probe_str("c", item->label);
        probe_s32("r", (long) answer);
        probe_hex("cmd", command);
        probe_end();
    }
    command = 0xBEEF;
    probe_zero(&message, sizeof(message));
    message.message = WM_KEYDOWN;
    message.wParam = 'A';
    answer = q100_is_accelerator(NULL, 5, &message, &command);
    probe_start("acc");
    probe_str("c", "nullh");
    probe_s32("r", (long) answer);
    probe_hex("cmd", command);
    probe_end();
}

/* ---- Q100OLE: OleDuplicateData, ReleaseStgMedium, OleQueryCreateFromData --------------------- */

static void q100_data_phase(void)
{
    HGLOBAL picture;
    HGLOBAL copy;
    HGLOBAL text;
    METAFILEPICT *from;
    METAFILEPICT *to;
    UINT source_size = 0;
    Q100Medium medium;
    void *name;
    LONG refs;

    q100_phase("data");
    if (q100_duplicate == NULL || q100_release_medium == NULL) {
        q100_absent("OleDuplicateData");
        return;
    }
    picture = q100_picture();
    if (picture == NULL) {
        q100_absent("metafile");
        return;
    }
    from = (METAFILEPICT *) GlobalLock(picture);
    source_size = from != NULL ? GetMetaFileBitsEx(from->hMF, 0, NULL) : 0;
    copy = q100_duplicate(picture, CF_METAFILEPICT, 0);
    to = copy != NULL ? (METAFILEPICT *) GlobalLock(copy) : NULL;
    probe_start("dup");
    probe_str("c", "mfp");
    probe_str("r", copy == NULL ? "null" : "set");
    if (to != NULL && from != NULL) {
        probe_s32("mm", to->mm);
        probe_s32("x", to->xExt);
        probe_s32("y", to->yExt);
        probe_str("mf", to->hMF == NULL ? "null" : to->hMF == from->hMF ? "same" : "new");
        probe_u32("sz", (DWORD) (to->hMF != NULL &&
                                 GetMetaFileBitsEx(to->hMF, 0, NULL) == source_size));
        probe_u32("mov", (DWORD) ((void *) to != (void *) copy));
    }
    probe_end();
    if (to != NULL) {
        GlobalUnlock(copy);
    }
    if (copy != NULL) {
        medium.tymed = Q100_TYMED_MFPICT;
        medium.handle = copy;
        medium.release = NULL;
        q100_release_medium(&medium);
        probe_start("rel");
        probe_str("c", "mfp");
        probe_u32("ty", medium.tymed);
        probe_str("h", medium.handle == NULL ? "null" : medium.handle == copy ? "kept" : "other");
        probe_str("u", medium.release == NULL ? "null" : "set");
        probe_end();
    }
    if (from != NULL) {
        DeleteMetaFile(from->hMF);
        GlobalUnlock(picture);
    }
    GlobalFree(picture);

    text = q100_block(q100_text, sizeof(q100_text));
    copy = text != NULL ? q100_duplicate(text, CF_TEXT, 0) : NULL;
    probe_start("dup");
    probe_str("c", "text");
    probe_str("r", copy == NULL ? "null" : "set");
    probe_u32("sz", copy != NULL ? GlobalSize(copy) : 0);
    probe_end();
    if (copy != NULL) {
        GlobalFree(copy);
    }
    probe_start("dup");
    probe_str("c", "null");
    probe_str("r", q100_duplicate(NULL, CF_TEXT, 0) == NULL ? "null" : "set");
    probe_end();

    refs = q100_thing_two.refs;
    medium.tymed = Q100_TYMED_HGLOBAL;
    medium.handle = text;
    medium.release = &q100_thing_two;
    q100_release_medium(&medium);
    probe_start("rel");
    probe_str("c", "holder");
    probe_u32("ty", medium.tymed);
    probe_str("h", medium.handle == NULL ? "null" : medium.handle == text ? "kept" : "other");
    probe_str("u", medium.release == NULL ? "null" : "set");
    probe_s32("drop", q100_thing_two.refs - refs);
    probe_u32("live", text != NULL ? GlobalSize(text) : 0);
    probe_end();
    if (text != NULL) {
        GlobalFree(text);
    }

    name = q100_task_alloc != NULL ? q100_task_alloc(64) : NULL;
    if (name != NULL) {
        const WORD *path = q100_w("C:\\W95T\\TMP\\Q100NONE.TMP");
        DWORD index;

        for (index = 0; index < 31; index++) {
            ((WORD *) name)[index] = path[index];
            if (path[index] == 0) {
                break;
            }
        }
        refs = q100_thing_two.refs;
        medium.tymed = Q100_TYMED_FILE;
        medium.handle = name;
        medium.release = &q100_thing_two;
        q100_release_medium(&medium);
        probe_start("rel");
        probe_str("c", "file");
        probe_u32("ty", medium.tymed);
        probe_str("h", medium.handle == NULL ? "null" : medium.handle == name ? "kept" : "other");
        probe_s32("drop", q100_thing_two.refs - refs);
        probe_end();
    }
}

typedef struct Q100QueryCase
{
    const char *label;
    const char *registered;
    UINT cf;
    DWORD tymed;
    int persist;
    int link;
} Q100QueryCase;

/* What each data object offers, whether it answers for IPersistStorage, and which call asks it. */
static const Q100QueryCase q100_query_cases[7] = {
    {"text", NULL, CF_TEXT, Q100_TYMED_HGLOBAL, 0, 0},
    {"textp", NULL, CF_TEXT, Q100_TYMED_HGLOBAL, 1, 0},
    {"mfp", NULL, CF_METAFILEPICT, Q100_TYMED_MFPICT, 0, 0},
    {"mfpp", NULL, CF_METAFILEPICT, Q100_TYMED_MFPICT, 1, 0},
    {"embed", "Embed Source", 0, 8, 0, 0},
    {"link", "Link Source", 0, Q100_TYMED_ISTREAM, 0, 1},
    {"linkt", NULL, CF_TEXT, Q100_TYMED_HGLOBAL, 0, 1},
};

static void q100_query_phase(void)
{
    Q100Data *object;
    Q100Result answer;
    DWORD index;

    q100_phase("query");
    if (q100_query_create == NULL || q100_query_link == NULL) {
        q100_absent("OleQueryCreateFromData");
        return;
    }
    for (index = 0; index < 7; index++) {
        const Q100QueryCase *item = &q100_query_cases[index];

        object = q100_data_new(item->persist);
        q100_data_offer(object,
                        item->registered != NULL ? RegisterClipboardFormatA(item->registered)
                                                 : item->cf,
                        item->tymed);
        q100_persist.head.asked = 0;
        q100_persist.calls = 0;
        answer = item->link ? q100_query_link(object) : q100_query_create(object);
        probe_start("qcr");
        probe_str("c", item->label);
        probe_hex("hr", (DWORD) answer);
        probe_u32("qi", object->head.asked);
        probe_hex("last", object->head.last);
        probe_s32("refs", object->head.refs);
        probe_u32("pcalls", q100_persist.calls);
        probe_s32("prefs", q100_persist.head.refs);
        probe_end();
        q100_data_print(item->label);
    }
    if (q100_is_valid != NULL) {
        probe_start("valid");
        probe_s32("null", (long) q100_is_valid(NULL));
        probe_s32("own", (long) q100_is_valid(&q100_thing_one));
        probe_end();
    }
}

/* ---- Q100OLE's children ---------------------------------------------------------------------- */

static void q100_kid_get(const char *label, const Q100Guid *clsid, Q100Factory *factory,
                         DWORD context)
{
    DWORD started = q100_now();

    q100_get_class(label, clsid, factory, context, NULL);
    probe_start("scmt");
    probe_str("c", label);
    probe_u32("el", (q100_now() - started + 5) / 10 * 10);
    probe_end();
}

/*
 * A class registered for a local server alone, asked for one by the same
 * thread: whether it is found there. Then OleUninitialize once more than
 * OleInitialize, and OleInitialize again.
 */
static void q100_kid_scm(void)
{
    DWORD cookie;
    Q100Result answer;

    if (q100_ole_initialize == NULL || q100_register_class == NULL ||
        q100_get_class_object == NULL || q100_revoke_class == NULL) {
        ExitProcess(Q100_CODE | 0xEE);
    }
    answer = q100_ole_initialize(NULL);
    probe_start("scm");
    probe_str("c", "init");
    probe_hex("hr", (DWORD) answer);
    probe_end();
    cookie = q100_register("lsingle", &q100_class_local1, &q100_factory_one,
                           Q100_CLSCTX_LOCAL_SERVER, Q100_REGCLS_SINGLEUSE);
    q100_kid_get("lsingle1", &q100_class_local1, &q100_factory_one, Q100_CLSCTX_LOCAL_SERVER);
    q100_kid_get("lsingle2", &q100_class_local1, &q100_factory_one, Q100_CLSCTX_LOCAL_SERVER);
    q100_kid_get("lsinglei", &q100_class_local1, &q100_factory_one, Q100_CLSCTX_INPROC_SERVER);
    q100_revoke("lsingle", cookie, &q100_factory_one);
    cookie = q100_register("lmulti", &q100_class_local2, &q100_factory_two,
                           Q100_CLSCTX_LOCAL_SERVER, Q100_REGCLS_MULTIPLEUSE);
    q100_kid_get("lmulti1", &q100_class_local2, &q100_factory_two, Q100_CLSCTX_LOCAL_SERVER);
    q100_kid_get("lmulti2", &q100_class_local2, &q100_factory_two, Q100_CLSCTX_LOCAL_SERVER);
    q100_kid_get("lmultia", &q100_class_local2, &q100_factory_two,
                 Q100_CLSCTX_LOCAL_SERVER | Q100_CLSCTX_INPROC_SERVER);
    q100_revoke("lmulti", cookie, &q100_factory_two);
    q100_ole_uninitialize();
    q100_ole_uninitialize();
    answer = q100_ole_initialize(NULL);
    probe_start("scm");
    probe_str("c", "again");
    probe_hex("hr", (DWORD) answer);
    probe_end();
    q100_ole_uninitialize();
    ExitProcess(Q100_CODE | Q100_KID_SCM);
}

/* A block's flags read once it may be gone: KERNEL32 checks the handle itself. */
static void q100_flags_line(const char *label, HGLOBAL block, UINT before, Q100Medium *medium)
{
    probe_start("relk");
    probe_str("c", label);
    probe_hex("pre", before);
    probe_hex("post", GlobalFlags(block));
    probe_u32("ty", medium->tymed);
    probe_str("u", medium->release == NULL ? "null" : "set");
    probe_end();
}

/*
 * A stream named "", which Windows 95 may take where ours refuses it, made in
 * a docfile of its own here: what the docfile does with it afterwards is not
 * known.
 */
static void q100_empty_name(void)
{
    void *bytes = NULL;
    void *storage = NULL;
    const DWORD create = Q100_STGM_CREATE | Q100_STGM_READWRITE | Q100_STGM_SHARE_EXCLUSIVE;

    if (q100_bytes_on_global == NULL || q100_make_docfile == NULL ||
        q100_bytes_on_global(NULL, TRUE, &bytes) != Q100_S_OK || bytes == NULL) {
        return;
    }
    if (q100_make_docfile(bytes, create, 0, &storage) == Q100_S_OK && storage != NULL) {
        q100_name_line(storage, "empty", q100_w(""), create);
        q100_element_lines(storage, "empty");
        q100_release(storage);
    }
    q100_release(bytes);
}

/*
 * OleDuplicateData of a picture with no metafile, ReleaseStgMedium on pictures
 * it frees or finds discarded, then on a pointer it cannot read and with a
 * holder that is not an object: the last two are where ours and Windows 95's
 * may part, so they come last.
 */
static void q100_kid_data(void)
{
    HGLOBAL empty;
    HGLOBAL copy;
    HGLOBAL block;
    METAFILEPICT *picture;
    Q100Medium medium;
    UINT before;
    HMETAFILE metafile;

    if (q100_duplicate == NULL || q100_release_medium == NULL) {
        ExitProcess(Q100_CODE | 0xEE);
    }
    empty = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, sizeof(METAFILEPICT));
    picture = empty != NULL ? (METAFILEPICT *) GlobalLock(empty) : NULL;
    if (picture != NULL) {
        picture->mm = MM_ANISOTROPIC;
        picture->xExt = 300;
        picture->yExt = 200;
        picture->hMF = NULL;
        GlobalUnlock(empty);
    }
    copy = empty != NULL ? q100_duplicate(empty, CF_METAFILEPICT, 0) : NULL;
    picture = copy != NULL ? (METAFILEPICT *) GlobalLock(copy) : NULL;
    probe_start("dupk");
    probe_str("c", "nomf");
    probe_str("r", copy == NULL ? "null" : "set");
    if (picture != NULL) {
        probe_s32("x", picture->xExt);
        probe_str("mf", picture->hMF == NULL ? "null" : "set");
        GlobalUnlock(copy);
    }
    probe_end();
    if (copy != NULL) {
        GlobalFree(copy);
    }
    if (empty != NULL) {
        GlobalFree(empty);
    }

    block = q100_picture();
    if (block != NULL) {
        picture = (METAFILEPICT *) GlobalLock(block);
        metafile = picture != NULL ? picture->hMF : NULL;
        if (picture != NULL) {
            GlobalUnlock(block);
        }
        before = GlobalFlags(block);
        medium.tymed = Q100_TYMED_MFPICT;
        medium.handle = block;
        medium.release = NULL;
        q100_release_medium(&medium);
        q100_flags_line("mfp", block, before, &medium);
        probe_start("relmf");
        probe_u32("type", metafile != NULL ? (DWORD) GetObjectType(metafile) : 0xFFFFFFFFUL);
        probe_end();
    }

    block = GlobalAlloc(GMEM_MOVEABLE | GMEM_DISCARDABLE | GMEM_ZEROINIT, sizeof(METAFILEPICT));
    if (block != NULL) {
        GlobalReAlloc(block, 0, GMEM_MOVEABLE);
        before = GlobalFlags(block);
        picture = (METAFILEPICT *) GlobalLock(block);
        probe_start("disc");
        probe_hex("flags", before);
        probe_u32("lock", (DWORD) (picture != NULL));
        probe_end();
        if (picture != NULL) {
            GlobalUnlock(block);
        }
        medium.tymed = Q100_TYMED_MFPICT;
        medium.handle = block;
        medium.release = NULL;
        q100_release_medium(&medium);
        q100_flags_line("disc", block, before, &medium);
    }

    q100_empty_name();

    q100_release_medium((Q100Medium *) 0x00000010UL);
    probe_start("relk");
    probe_str("c", "badptr");
    probe_str("back", "1");
    probe_end();

    block = GlobalAlloc(GMEM_MOVEABLE, 16);
    medium.tymed = Q100_TYMED_HGLOBAL;
    medium.handle = block;
    medium.release = (void *) 0x00000010UL;
    before = block != NULL ? GlobalFlags(block) : 0xFFFF;
    q100_release_medium(&medium);
    q100_flags_line("badunk", block, before, &medium);
    ExitProcess(Q100_CODE | Q100_KID_DATA);
}

static void q100_kid(DWORD role)
{
    probe_begin(Q100_OBJECTS_ID);
    q100_bind(1);
    if (role == Q100_KID_SCM) {
        q100_kid_scm();
    }
    if (role == Q100_KID_DATA) {
        q100_kid_data();
    }
    ExitProcess(Q100_CODE | 0xFF);
}

/* Starts this program as child @p role and waits for it; its lines are its own. */
static void q100_kid_run(DWORD role, const char *label)
{
    PROCESS_INFORMATION process;
    char arguments[24];
    DWORD code = 0;
    DWORD length;
    int killed = 0;
    BOOL spawned;

    q100_copy(arguments, Q100_KID " 0", sizeof(arguments));
    length = (DWORD) lstrlenA(arguments);
    arguments[length - 1] = (char) ('0' + role);
    spawned = probe_spawn_self(arguments, &process);
    if (spawned) {
        if (WaitForSingleObject(process.hProcess, Q100_KID_MS) != WAIT_OBJECT_0) {
            TerminateProcess(process.hProcess, 0xDEAD);
            WaitForSingleObject(process.hProcess, 3000);
            killed = 1;
        }
        GetExitCodeProcess(process.hProcess, &code);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    probe_start("kid");
    probe_str("c", label);
    probe_u32("spawned", (DWORD) spawned);
    probe_hex("code", code);
    probe_u32("killed", (DWORD) killed);
    probe_end();
}

static void q100_objects(void)
{
    q100_init_phase();
    if (q100_ole_initialize == NULL) {
        return;
    }
    q100_malloc_phase();
    q100_guid_phase();
    q100_class_phase();
    q100_lib_phase();
    q100_lock_phase();
    q100_stream_phase();
    q100_storage_phase();
    q100_compobj_phase();
    q100_advise_phase();
    if (!q100_too_late("moniker")) {
        q100_moniker_phase();
        q100_rot_phase();
    }
    q100_accel_phase();
    q100_data_phase();
    q100_query_phase();
    q100_ole_uninitialize();
    if (!q100_too_late("kids")) {
        q100_phase("kids");
        q100_kid_run(Q100_KID_SCM, "scm");
        q100_kid_run(Q100_KID_DATA, "data");
    }
}

/* ---- Q100OREG: what the registry says of classes --------------------------------------------- */

/* A key this entry makes under HKEY_CLASSES_ROOT, with the default value it gives it, if any. */
typedef struct Q100Key
{
    const char *path;
    const char *value;
} Q100Key;

static char q100_key_a[48];
static char q100_key_e[48];
static char q100_key_z[48];
static char q100_key_n[48];
static char q100_path[128];

/* "CLSID\{...}" and @p below joined into q100_path. */
static const char *q100_class_path(const char *class_key, const char *below)
{
    q100_copy(q100_path, class_key, sizeof(q100_path));
    if (below != NULL) {
        DWORD length = (DWORD) lstrlenA(q100_path);

        q100_path[length] = '\\';
        q100_copy(q100_path + length + 1, below, sizeof(q100_path) - length - 1);
    }
    return q100_path;
}

static void q100_make_class_key(char *out, const Q100Guid *clsid)
{
    char text[40];

    q100_guid_text(clsid, text);
    q100_copy(out, "CLSID\\", 48);
    q100_copy(out + 6, text, 42);
}

/* Made in this order and deleted in the reverse one, so no key is deleted with keys under it. */
static const char *const q100_keys_made[] = {
    "W95T.Q100A", "W95T.Q100A\\CLSID", "W95T.Q100B", "W95T.Q100B\\CLSID",
};

static LONG q100_set_default(const char *path, const char *value)
{
    HKEY key;
    LONG answer = RegCreateKeyA(HKEY_CLASSES_ROOT, path, &key);

    if (answer != ERROR_SUCCESS) {
        return answer;
    }
    if (value != NULL) {
        answer = RegSetValueA(key, NULL, REG_SZ, value, (DWORD) lstrlenA(value));
    }
    RegCloseKey(key);
    return answer;
}

/* The class keys: A with values, E with keys and no values, Z with empty values; N none. */
static DWORD q100_make_keys(void)
{
    char text[40];
    DWORD failed = 0;

    q100_guid_text(&q100_class_a, text);
    failed += q100_set_default("W95T.Q100A", "Q100 ProgID A") != ERROR_SUCCESS;
    failed += q100_set_default("W95T.Q100A\\CLSID", text) != ERROR_SUCCESS;
    failed += q100_set_default("W95T.Q100B\\CLSID", "W95T.Q100A") != ERROR_SUCCESS;
    failed += q100_set_default(q100_key_a, "Q100 Object A") != ERROR_SUCCESS;
    failed +=
        q100_set_default(q100_class_path(q100_key_a, "ProgID"), "W95T.Q100A") != ERROR_SUCCESS;
    failed += q100_set_default(q100_class_path(q100_key_a, "AuxUserType\\2"), "Q100 A") !=
              ERROR_SUCCESS;
    failed += q100_set_default(q100_class_path(q100_key_a, "MiscStatus"), "17") != ERROR_SUCCESS;
    failed += q100_set_default(q100_class_path(q100_key_a, "MiscStatus\\1"), "3") != ERROR_SUCCESS;
    failed += q100_set_default(q100_key_e, NULL) != ERROR_SUCCESS;
    failed += q100_set_default(q100_class_path(q100_key_e, "ProgID"), NULL) != ERROR_SUCCESS;
    failed +=
        q100_set_default(q100_class_path(q100_key_e, "AuxUserType\\2"), NULL) != ERROR_SUCCESS;
    failed += q100_set_default(q100_class_path(q100_key_e, "MiscStatus"), NULL) != ERROR_SUCCESS;
    failed += q100_set_default(q100_key_z, "") != ERROR_SUCCESS;
    failed += q100_set_default(q100_class_path(q100_key_z, "ProgID"), "") != ERROR_SUCCESS;
    return failed;
}

static DWORD q100_drop_key(const char *path, DWORD *dropped)
{
    LONG answer = RegDeleteKeyA(HKEY_CLASSES_ROOT, path);

    if (answer == ERROR_SUCCESS) {
        (*dropped)++;
    }
    return answer == ERROR_SUCCESS || answer == ERROR_FILE_NOT_FOUND || answer == ERROR_BADKEY ? 0
                                                                                               : 1;
}

/* Every key this entry makes, leaves first; the count deleted. */
static DWORD q100_drop_keys(void)
{
    static const char *const a_below[] = {"TreatAs", "ProgID", "AuxUserType\\2", "AuxUserType",
                                          "MiscStatus\\1", "MiscStatus"};
    static const char *const e_below[] = {"ProgID", "AuxUserType\\2", "AuxUserType", "MiscStatus"};
    DWORD dropped = 0;
    DWORD index;

    for (index = 0; index < sizeof(a_below) / sizeof(a_below[0]); index++) {
        q100_drop_key(q100_class_path(q100_key_a, a_below[index]), &dropped);
    }
    q100_drop_key(q100_key_a, &dropped);
    for (index = 0; index < sizeof(e_below) / sizeof(e_below[0]); index++) {
        q100_drop_key(q100_class_path(q100_key_e, e_below[index]), &dropped);
    }
    q100_drop_key(q100_key_e, &dropped);
    q100_drop_key(q100_class_path(q100_key_z, "ProgID"), &dropped);
    q100_drop_key(q100_key_z, &dropped);
    for (index = sizeof(q100_keys_made) / sizeof(q100_keys_made[0]); index > 0; index--) {
        q100_drop_key(q100_keys_made[index - 1], &dropped);
    }
    return dropped;
}

/* How many of the keys this entry makes are there now. */
static DWORD q100_keys_there(void)
{
    static const char *const tops[6] = {"W95T.Q100A", "W95T.Q100B", q100_key_a,
                                        q100_key_e,   q100_key_z,   q100_key_n};
    DWORD there = 0;
    DWORD index;
    HKEY key;

    for (index = 0; index < 6; index++) {
        if (RegOpenKeyA(HKEY_CLASSES_ROOT, tops[index], &key) == ERROR_SUCCESS) {
            there++;
            RegCloseKey(key);
        }
    }
    return there;
}

/* RegQueryValueA's answer for a key's default value, with the size and first byte it gave. */
static void q100_query_line(const char *label, const char *path, int size_only)
{
    char value[64];
    LONG size = sizeof(value);
    LONG answer;

    q100_fill(value, 'x', sizeof(value));
    answer = RegQueryValueA(HKEY_CLASSES_ROOT, path, size_only ? NULL : value, &size);
    probe_start("rqv");
    probe_str("c", label);
    probe_s32("r", answer);
    probe_s32("sz", size);
    probe_hex("b0", size_only ? 0 : (DWORD) (BYTE) value[0]);
    probe_end();
}

static void q100_query_ex_line(const char *label, const char *path)
{
    HKEY key;
    BYTE value[64];
    DWORD size = sizeof(value);
    DWORD type = 0xEEEE;
    LONG answer = RegOpenKeyA(HKEY_CLASSES_ROOT, path, &key);

    if (answer == ERROR_SUCCESS) {
        q100_fill(value, 'x', sizeof(value));
        answer = RegQueryValueExA(key, "", NULL, &type, value, &size);
        RegCloseKey(key);
    }
    probe_start("rqvx");
    probe_str("c", label);
    probe_s32("r", answer);
    probe_hex("t", type);
    probe_u32("sz", size);
    probe_hex("b0", value[0]);
    probe_end();
}

static void q100_progid_line(const char *label, const char *progid, int as_string)
{
    Q100Guid got;
    Q100Result answer;

    q100_fill(&got, 0xAA, sizeof(got));
    if (as_string) {
        answer = q100_clsid_from_string(q100_w(progid), &got);
    } else {
        answer = q100_clsid_from_progid(q100_w(progid), &got);
    }
    q100_text_guid_line(as_string ? "s2g" : "p2g", label, answer, &got);
}

static void q100_class_text_line(const char *tag, const char *label, Q100Result answer,
                                 WORD *text)
{
    probe_start(tag);
    probe_str("c", label);
    probe_hex("hr", (DWORD) answer);
    q100_wide_field("t", text);
    probe_end();
    if (text != NULL && q100_task_free != NULL) {
        q100_task_free(text);
    }
}

static void q100_user_type_line(const char *label, const Q100Guid *clsid, DWORD form)
{
    WORD *text = (WORD *) 1;
    Q100Result answer = q100_user_type(clsid, form, &text);

    q100_class_text_line("utype", label, answer, text == (WORD *) 1 ? NULL : text);
}

static void q100_misc_line(const char *label, const Q100Guid *clsid, DWORD aspect)
{
    DWORD status = Q100_SENTINEL;
    Q100Result answer = q100_misc_status(clsid, aspect, &status);

    probe_start("misc");
    probe_str("c", label);
    probe_u32("a", aspect);
    probe_hex("hr", (DWORD) answer);
    probe_hex("s", status);
    probe_end();
}

static void q100_treat_line(const char *label, const Q100Guid *old_class, const Q100Guid *new_class)
{
    Q100Guid got;
    Q100Result answer = q100_treat_as(old_class, new_class);
    Q100Result read = 0;

    probe_start("treat");
    probe_str("c", label);
    probe_hex("hr", (DWORD) answer);
    if (q100_get_treat_as != NULL) {
        q100_fill(&got, 0xAA, sizeof(got));
        read = q100_get_treat_as(old_class, &got);
        probe_hex("get", (DWORD) read);
        probe_str("to", q100_same_guid(&got, &q100_class_e)   ? "e"
                        : q100_same_guid(&got, old_class)     ? "self"
                        : q100_same_guid(&got, &q100_guid_null) ? "null"
                                                                : "other");
    } else {
        probe_str("get", "absent");
    }
    probe_end();
}

static void q100_classes(void)
{
    DWORD stale;
    DWORD failed;
    DWORD dropped;
    WORD *text;
    Q100Result answer;

    q100_make_class_key(q100_key_a, &q100_class_a);
    q100_make_class_key(q100_key_e, &q100_class_e);
    q100_make_class_key(q100_key_z, &q100_class_z);
    q100_make_class_key(q100_key_n, &q100_class_n);
    q100_phase("keys");
    stale = q100_keys_there();
    if (stale != 0) {
        q100_drop_keys();
    }
    failed = q100_make_keys();
    probe_start("keys");
    probe_u32("stale", stale);
    probe_u32("failed", failed);
    probe_u32("there", q100_keys_there());
    probe_end();

    q100_phase("rqv");
    q100_query_line("e", q100_key_e, 0);
    q100_query_line("eprog", q100_class_path(q100_key_e, "ProgID"), 0);
    q100_query_line("esize", q100_key_e, 1);
    q100_query_line("z", q100_key_z, 0);
    q100_query_line("a", q100_key_a, 0);
    q100_query_line("n", q100_key_n, 0);
    q100_query_ex_line("e", q100_key_e);
    q100_query_ex_line("z", q100_key_z);
    q100_query_ex_line("a", q100_key_a);

    if (q100_ole_initialize == NULL || q100_clsid_from_progid == NULL ||
        q100_clsid_from_string == NULL || q100_progid_from_clsid == NULL ||
        q100_user_type == NULL || q100_misc_status == NULL || q100_treat_as == NULL) {
        q100_absent("CLSIDFromProgID");
    } else {
        q100_ole_initialize(NULL);
        q100_phase("progid");
        q100_progid_line("a", "W95T.Q100A", 0);
        q100_progid_line("chain", "W95T.Q100B", 0);
        q100_progid_line("astr", "W95T.Q100A", 1);
        q100_progid_line("chainstr", "W95T.Q100B", 1);
        q100_progid_line("lower", "w95t.q100a", 0);
        q100_progid_line("none", "W95T.NoSuchClass", 0);
        q100_progid_line("empty", "", 0);

        q100_phase("byclass");
        text = (WORD *) 1;
        answer = q100_progid_from_clsid(&q100_class_a, &text);
        q100_class_text_line("pid", "a", answer, text == (WORD *) 1 ? NULL : text);
        text = (WORD *) 1;
        answer = q100_progid_from_clsid(&q100_class_e, &text);
        q100_class_text_line("pid", "e", answer, text == (WORD *) 1 ? NULL : text);
        text = (WORD *) 1;
        answer = q100_progid_from_clsid(&q100_class_z, &text);
        q100_class_text_line("pid", "z", answer, text == (WORD *) 1 ? NULL : text);
        text = (WORD *) 1;
        answer = q100_progid_from_clsid(&q100_class_n, &text);
        q100_class_text_line("pid", "n", answer, text == (WORD *) 1 ? NULL : text);
        q100_user_type_line("a1", &q100_class_a, 1);
        q100_user_type_line("a2", &q100_class_a, 2);
        q100_user_type_line("a3", &q100_class_a, 3);
        q100_user_type_line("e1", &q100_class_e, 1);
        q100_user_type_line("e2", &q100_class_e, 2);
        q100_user_type_line("z1", &q100_class_z, 1);
        q100_user_type_line("n1", &q100_class_n, 1);
        q100_misc_line("a", &q100_class_a, 1);
        q100_misc_line("a", &q100_class_a, 4);
        q100_misc_line("e", &q100_class_e, 1);
        q100_misc_line("z", &q100_class_z, 1);
        q100_misc_line("n", &q100_class_n, 1);

        q100_phase("treat");
        q100_treat_line("nullfirst", &q100_class_a, &q100_guid_null);
        q100_treat_line("set", &q100_class_a, &q100_class_e);
        q100_treat_line("null", &q100_class_a, &q100_guid_null);
        q100_treat_line("missing", &q100_class_n, &q100_class_e);
        q100_ole_uninitialize();
    }

    q100_phase("restore");
    dropped = q100_drop_keys();
    probe_start("restore");
    probe_u32("dropped", dropped);
    probe_u32("left", q100_keys_there());
    probe_u32("restored", (DWORD) (q100_keys_there() == 0));
    probe_end();
}

/* ---- Q100OCLP: OLE's clipboard --------------------------------------------------------------- */

#define Q100_KEEP_MAX 8
#define Q100_KEEP_BYTES 16384

typedef struct Q100Kept
{
    UINT cf;
    DWORD size;
    DWORD offset;
} Q100Kept;

static HWND q100_window;
static Q100Kept q100_kept[Q100_KEEP_MAX];
static DWORD q100_kept_count;
static BYTE q100_kept_bytes[Q100_KEEP_BYTES];

/* Formats whose data is a plain block of memory, the ones this entry can put back. */
static int q100_keepable(UINT cf)
{
    if (cf >= 0xC000) {
        return 1;
    }
    return cf == CF_TEXT || cf == CF_OEMTEXT || cf == CF_DIB || cf == CF_SYLK || cf == CF_DIF ||
           cf == CF_RIFF || cf == CF_WAVE || cf == CF_UNICODETEXT || cf == 16;
}

/* What the clipboard held when the entry started, kept to be put back. */
static void q100_keep(void)
{
    UINT cf = 0;
    DWORD formats = 0;
    DWORD lost = 0;
    DWORD used = 0;

    q100_kept_count = 0;
    if (!OpenClipboard(q100_window)) {
        probe_start("keep");
        probe_str("open", "fail");
        probe_end();
        return;
    }
    for (cf = EnumClipboardFormats(0); cf != 0; cf = EnumClipboardFormats(cf)) {
        HANDLE data;
        const BYTE *from;
        DWORD size;
        DWORD index;

        formats++;
        data = q100_keepable(cf) ? GetClipboardData(cf) : NULL;
        size = data != NULL ? GlobalSize(data) : 0;
        from = data != NULL ? (const BYTE *) GlobalLock(data) : NULL;
        if (from == NULL || q100_kept_count >= Q100_KEEP_MAX || used + size > Q100_KEEP_BYTES) {
            if (from != NULL) {
                GlobalUnlock(data);
            }
            lost++;
            continue;
        }
        for (index = 0; index < size; index++) {
            q100_kept_bytes[used + index] = from[index];
        }
        GlobalUnlock(data);
        q100_kept[q100_kept_count].cf = cf;
        q100_kept[q100_kept_count].size = size;
        q100_kept[q100_kept_count].offset = used;
        q100_kept_count++;
        used += size;
    }
    CloseClipboard();
    probe_start("keep");
    probe_u32("n", formats);
    probe_u32("kept", q100_kept_count);
    probe_u32("bytes", used);
    probe_u32("lost", lost);
    probe_end();
}

static void q100_put_back(void)
{
    DWORD index;
    DWORD put = 0;
    int opened = OpenClipboard(q100_window);

    if (opened) {
        EmptyClipboard();
        for (index = 0; index < q100_kept_count; index++) {
            HGLOBAL block =
                q100_block(q100_kept_bytes + q100_kept[index].offset, q100_kept[index].size);

            if (block != NULL && SetClipboardData(q100_kept[index].cf, block) != NULL) {
                put++;
            }
        }
        CloseClipboard();
    }
    probe_start("restore");
    probe_u32("open", (DWORD) opened);
    probe_u32("put", put);
    probe_u32("n", (DWORD) CountClipboardFormats());
    probe_u32("restored", (DWORD) (opened && put == q100_kept_count));
    probe_end();
}

/* USER32's list of formats, and who owns the clipboard. */
static void q100_formats_lines(const char *when)
{
    HWND owner = GetClipboardOwner();
    DWORD process = 0;
    char name[40];
    UINT cf;
    DWORD index = 0;

    name[0] = '\0';
    if (owner != NULL) {
        GetWindowThreadProcessId(owner, &process);
        GetClassNameA(owner, name, sizeof(name));
    }
    probe_start("owner");
    probe_str("w", when);
    probe_str("o", owner == NULL                           ? "null"
                   : owner == q100_window                  ? "self"
                   : process == GetCurrentProcessId()      ? "own"
                                                           : "other");
    probe_str("cls", name);
    probe_u32("n", (DWORD) CountClipboardFormats());
    probe_end();
    if (!OpenClipboard(q100_window)) {
        probe_start("cfmt");
        probe_str("w", when);
        probe_str("open", "fail");
        probe_end();
        return;
    }
    for (cf = EnumClipboardFormats(0); cf != 0 && index < 24; cf = EnumClipboardFormats(cf)) {
        probe_start("cfmt");
        probe_str("w", when);
        probe_u32("i", index++);
        q100_cf_field("cf", cf);
        probe_end();
    }
    CloseClipboard();
}

/* Each format rendered through USER32, as any other program would ask. */
static void q100_render_lines(void)
{
    static const UINT predefined[3] = {CF_TEXT, CF_METAFILEPICT, CF_BITMAP};
    UINT formats[7];
    DWORD index;

    formats[0] = predefined[0];
    formats[1] = q100_cf_private;
    formats[2] = q100_cf_stream;
    formats[3] = predefined[1];
    formats[4] = predefined[2];
    formats[5] = 0x0300;
    formats[6] = RegisterClipboardFormatA("Ole Private Data");
    if (!OpenClipboard(q100_window)) {
        probe_start("rend");
        probe_str("open", "fail");
        probe_end();
        return;
    }
    for (index = 0; index < 7; index++) {
        HANDLE data = GetClipboardData(formats[index]);
        const char *bytes;

        probe_start("rend");
        q100_cf_field("cf", formats[index]);
        probe_str("h", data == NULL ? "null" : "set");
        if (data != NULL && formats[index] == CF_METAFILEPICT) {
            METAFILEPICT *picture = (METAFILEPICT *) GlobalLock(data);

            if (picture != NULL) {
                probe_s32("mm", picture->mm);
                probe_s32("x", picture->xExt);
                probe_s32("y", picture->yExt);
                probe_str("mf", picture->hMF == NULL ? "null" : "set");
                GlobalUnlock(data);
            }
        } else if (data != NULL && formats[index] == CF_BITMAP) {
            BITMAP shape;

            probe_zero(&shape, sizeof(shape));
            GetObjectA(data, sizeof(shape), &shape);
            probe_point("wh", shape.bmWidth, shape.bmHeight);
        } else if (data != NULL) {
            probe_u32("sz", GlobalSize(data));
            bytes = (const char *) GlobalLock(data);
            if (bytes != NULL && (formats[index] == CF_TEXT || formats[index] == q100_cf_stream)) {
                char text[24];

                lstrcpynA(text, bytes, sizeof(text));
                probe_str("t", text);
            }
            if (bytes != NULL) {
                probe_hex("crc", probe_crc32(0, bytes, GlobalSize(data)));
                GlobalUnlock(data);
            }
        }
        probe_end();
    }
    CloseClipboard();
}

/* What OleGetClipboard's object answers, and which calls reach this program's object meanwhile. */
static void q100_reader_lines(void)
{
    void *reader = (void *) 1;
    void *list = NULL;
    Q100Format format;
    Q100Medium medium;
    Q100Result answer;
    ULONG fetched;
    DWORD index;

    answer = q100_get_clipboard(&reader);
    probe_start("ogc");
    probe_hex("hr", (DWORD) answer);
    probe_str("o", reader == NULL                      ? "null"
                   : reader == (void *) 1             ? "kept"
                   : reader == (void *) &q100_data    ? "same"
                                                      : "other");
    probe_end();
    if (answer != Q100_S_OK || reader == NULL || reader == (void *) 1) {
        return;
    }
    format.cf = CF_TEXT;
    format.device = NULL;
    format.aspect = Q100_DVASPECT_CONTENT;
    format.index = -1;
    format.tymed = Q100_TYMED_HGLOBAL;
    probe_zero(&medium, sizeof(medium));
    answer = Q100_TABLE(reader, Q100DataTable)->get_data(reader, &format, &medium);
    probe_start("ogd");
    probe_str("c", "text");
    probe_hex("hr", (DWORD) answer);
    probe_u32("ty", medium.tymed);
    probe_u32("sz", medium.tymed == Q100_TYMED_HGLOBAL && medium.handle != NULL
                        ? GlobalSize(medium.handle)
                        : 0);
    probe_end();
    if (answer == Q100_S_OK) {
        q100_release_medium(&medium);
    }
    format.cf = (WORD) q100_cf_stream;
    format.tymed = Q100_TYMED_ISTREAM;
    probe_zero(&medium, sizeof(medium));
    answer = Q100_TABLE(reader, Q100DataTable)->get_data(reader, &format, &medium);
    probe_start("ogd");
    probe_str("c", "strm");
    probe_hex("hr", (DWORD) answer);
    probe_u32("ty", medium.tymed);
    probe_end();
    if (answer == Q100_S_OK) {
        q100_release_medium(&medium);
    }
    format.cf = CF_METAFILEPICT;
    format.tymed = Q100_TYMED_MFPICT;
    answer = Q100_TABLE(reader, Q100DataTable)->query_get_data(reader, &format);
    probe_start("ogq");
    probe_str("c", "mfp");
    probe_hex("hr", (DWORD) answer);
    probe_end();
    answer = Q100_TABLE(reader, Q100DataTable)->enum_formats(reader, Q100_DATADIR_GET, &list);
    probe_start("oge");
    probe_hex("hr", (DWORD) answer);
    probe_end();
    for (index = 0; answer == Q100_S_OK && list != NULL && index < 12; index++) {
        probe_zero(&format, sizeof(format));
        fetched = 0;
        if (Q100_TABLE(list, Q100EnumTable)->next(list, 1, &format, &fetched) != Q100_S_OK) {
            break;
        }
        probe_start("ogf");
        probe_u32("i", index);
        q100_cf_field("cf", format.cf);
        probe_u32("ty", format.tymed);
        probe_u32("asp", format.aspect);
        probe_s32("li", format.index);
        probe_str("td", format.device == NULL ? "null" : "set");
        probe_end();
        if (format.device != NULL && q100_task_free != NULL) {
            q100_task_free(format.device);
        }
    }
    q100_release(list);
    probe_start("ogc");
    probe_str("c", "gone");
    probe_u32("left", q100_release(reader));
    probe_end();
}

static LRESULT CALLBACK q100_window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

static void q100_clipboard(void)
{
    WNDCLASSA window_class;
    Q100Data *object;
    Q100Result answer;

    probe_zero(&window_class, sizeof(window_class));
    window_class.lpfnWndProc = q100_window_proc;
    window_class.hInstance = q100_instance;
    window_class.lpszClassName = Q100_CLASS;
    RegisterClassA(&window_class);
    q100_window = CreateWindowExA(0, Q100_CLASS, "Q100 clip", WS_POPUP, 0, 0, 10, 10, NULL, NULL,
                                  q100_instance, NULL);
    q100_cf_private = RegisterClipboardFormatA("Q100 Private");
    q100_cf_stream = RegisterClipboardFormatA("Q100 Stream");
    q100_phase("keep");
    q100_keep();
    if (q100_ole_initialize == NULL || q100_set_clipboard == NULL || q100_get_clipboard == NULL ||
        q100_flush_clipboard == NULL || q100_is_current == NULL || q100_release_medium == NULL) {
        q100_absent("OleSetClipboard");
        q100_put_back();
        return;
    }
    q100_ole_initialize(NULL);
    object = q100_data_new(0);
    q100_data_offer(object, CF_TEXT, Q100_TYMED_HGLOBAL);
    q100_data_offer(object, q100_cf_private, Q100_TYMED_HGLOBAL);
    q100_data_offer(object, q100_cf_stream, Q100_TYMED_ISTREAM);
    q100_data_offer(object, CF_METAFILEPICT, Q100_TYMED_MFPICT);
    q100_data_offer(object, 0x0300, Q100_TYMED_HGLOBAL);
    q100_data_offer(object, CF_TEXT, Q100_TYMED_ISTREAM);
    q100_data_offer(object, CF_BITMAP, Q100_TYMED_GDI);

    q100_phase("set");
    answer = q100_set_clipboard(object);
    probe_start("set");
    probe_hex("hr", (DWORD) answer);
    probe_s32("refs", object->head.refs);
    probe_end();
    q100_data_print("set");
    q100_formats_lines("set");

    q100_phase("render");
    q100_render_lines();
    q100_data_print("render");
    q100_formats_lines("render");

    q100_phase("get");
    q100_reader_lines();
    q100_data_print("get");
    probe_start("cur");
    probe_hex("own", (DWORD) q100_is_current(object));
    probe_hex("null", (DWORD) q100_is_current(NULL));
    probe_end();

    q100_phase("flush");
    answer = q100_flush_clipboard();
    probe_start("flush");
    probe_hex("hr", (DWORD) answer);
    probe_s32("refs", object->head.refs);
    probe_hex("cur", (DWORD) q100_is_current(object));
    probe_end();
    q100_data_print("flush");
    q100_formats_lines("flush");

    q100_phase("empty");
    answer = q100_set_clipboard(NULL);
    probe_start("empty");
    probe_hex("hr", (DWORD) answer);
    probe_u32("n", (DWORD) CountClipboardFormats());
    probe_s32("refs", object->head.refs);
    probe_end();
    q100_data_print("empty");
    q100_ole_uninitialize();

    q100_phase("restore");
    q100_put_back();
    DestroyWindow(q100_window);
}

/* ---- the entry ------------------------------------------------------------------------------- */

void w95t_entry(void)
{
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    q100_started = GetTickCount();
    q100_instance = GetModuleHandleA(NULL);
    if (probe_has_argument(Q100_KID)) {
        q100_kid(probe_argument_hex(Q100_KID));
    }
    if (probe_has_argument(Q100_CLIP)) {
        q100_mode = 2;
        q100_id = Q100_CLIP_ID;
    } else if (probe_has_argument(Q100_CLASSES)) {
        q100_mode = 1;
        q100_id = Q100_CLASSES_ID;
    } else {
        q100_id = Q100_OBJECTS_ID;
    }
    probe_begin(q100_id);
    probe_in_init(q100_id);
    probe_env("start");
    q100_bind(0);
    if (q100_mode == 2) {
        q100_clipboard();
    } else if (q100_mode == 1) {
        q100_classes();
    } else {
        q100_objects();
    }
    q100_phase_end();
    probe_env("end");
    probe_finish();
}
