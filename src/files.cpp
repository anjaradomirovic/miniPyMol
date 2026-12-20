#include "files.h"
#include <cctype>
#include <cstdio>
#include <cstring>

// Citanje foldera se razlikuje po operativnom sistemu.
#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#endif

// Da li se ime zavrsava na ".pdb" (velika ili mala slova).
static bool is_pdb_name(const char* name) {
    size_t length = strlen(name);
    if (length < 4) return false;
    const char* end = name + length - 4;
    return end[0] == '.' && tolower(end[1]) == 'p' && tolower(end[2]) == 'd' && tolower(end[3]) == 'b';
}

static void add_name(FileList& list, const char* name) {
    if (!is_pdb_name(name) || list.count == MAX_FILES) return;
    snprintf(list.names[list.count], MAX_NAME_LENGTH, "%s", name);
    list.count++;
}

void list_pdb_files(const char* folder, FileList& list) {
    list.count = 0;
#ifdef _WIN32
    char pattern[MAX_PATH_LENGTH];
    snprintf(pattern, sizeof(pattern), "%s/*", folder);
    WIN32_FIND_DATAA found;
    HANDLE handle = FindFirstFileA(pattern, &found);
    if (handle == INVALID_HANDLE_VALUE) return;
    do {
        add_name(list, found.cFileName);
    } while (FindNextFileA(handle, &found));
    FindClose(handle);
#else
    DIR* directory = opendir(folder);
    if (!directory) return;
    for (dirent* entry = readdir(directory); entry != NULL; entry = readdir(directory)) {
        add_name(list, entry->d_name);
    }
    closedir(directory);
#endif
}

const char* file_name(const char* path) {
    const char* name = path;
    for (const char* c = path; *c != 0; c++) {
        if (*c == '/' || *c == '\\') name = c + 1;
    }
    return name;
}

bool file_exists(const char* path) {
    FILE* file = fopen(path, "rb");
    if (!file) return false;
    fclose(file);
    return true;
}

bool copy_file(const char* source, const char* destination) {
    FILE* input = fopen(source, "rb");
    if (!input) return false;
    FILE* output = fopen(destination, "wb");
    if (!output) {
        fclose(input);
        return false;
    }
    char buffer[4096];
    bool ok = true;
    size_t count = fread(buffer, 1, sizeof(buffer), input);
    while (count > 0 && ok) {
        ok = fwrite(buffer, 1, count, output) == count;
        count = fread(buffer, 1, sizeof(buffer), input);
    }
    fclose(input);
    if (fclose(output) != 0) ok = false;
    return ok;
}
