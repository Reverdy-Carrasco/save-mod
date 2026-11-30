// The computer's stand-ins for examples/save-mod/mtp.cpp (version 13): a disk of names and sizes, and the disk mode's
// calls the file makes. Used by tests/mtp-test.cpp only.
#ifndef SAVE_MOD_MOCK_MTP_H
#define SAVE_MOD_MOCK_MTP_H

#define OP1F_NAMED(x)

namespace mock_mtp {
enum { MOST = 128, NAME = 96 };
struct Entry { char path[NAME]; int size; int folder; };
extern Entry disk[MOST]; extern int entries;
extern char added[MOST][NAME]; extern int adds;          // the names the file adder was given, in order
extern char made[MOST][NAME]; extern int makes;          // the paths the file class's constructor was given
extern int tape_place;                                   // what the behaviour's tape place answers
extern void* add_answer;                                 // what the file adder answers
int find(const char* path);
void put(const char* path, int size, int folder);
}

static inline int mock_file_size(const char* path) {
    int i = mock_mtp::find(path); return i < 0 || mock_mtp::disk[i].folder ? -1 : mock_mtp::disk[i].size;
}
static inline int mock_is_folder(const char* path) { int i = mock_mtp::find(path); return i >= 0 && mock_mtp::disk[i].folder; }
static inline int mock_open(const char* path, const char*) { mock_mtp::put(path, 0, 0); return 3; }
static inline void mock_close(int) {}
static inline void* mock_add_file(void*, const char* name) {
    int a = mock_mtp::adds++; int k = 0; for (; name[k]; ++k) mock_mtp::added[a][k] = name[k]; mock_mtp::added[a][k] = 0;
    return mock_mtp::add_answer;
}
static inline void* mock_heap(unsigned bytes) { static char room[mock_mtp::MOST][0x40]; static int n; (void)bytes; return room[n++ % mock_mtp::MOST]; }
static inline void mock_ctor(void*, const char* path) {
    int m = mock_mtp::makes++; int k = 0; for (; path[k]; ++k) mock_mtp::made[m][k] = path[k]; mock_mtp::made[m][k] = 0;
}
static inline int mock_tape_place(void*) { return mock_mtp::tape_place; }

#define STOCK_ADD_FILE mock_add_file
#define STOCK_HEAP_ALLOC mock_heap
#define STOCK_FS_FILE_CTOR mock_ctor
#define STOCK_FILE_SIZE mock_file_size
#define STOCK_IS_FOLDER mock_is_folder
#define STOCK_OPEN mock_open
#define STOCK_CLOSE mock_close
#define STOCK_TAPE_PLACE mock_tape_place
#endif
