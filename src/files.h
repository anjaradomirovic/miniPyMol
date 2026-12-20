#pragma once

#define MAX_FILES 100
#define MAX_PATH_LENGTH 1024
#define MAX_NAME_LENGTH 260

// Spisak .pdb fajlova u jednom folderu.
struct FileList {
    char names[MAX_FILES][MAX_NAME_LENGTH];
    int count;
};

void list_pdb_files(const char* folder, FileList& list);

// Samo ime fajla iz pune putanje ("C:/a/b.pdb" -> "b.pdb").
const char* file_name(const char* path);

bool file_exists(const char* path);
bool copy_file(const char* source, const char* destination);
