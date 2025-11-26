#ifndef _WIN32
#define _XOPEN_SOURCE 700
#define _POSIX_C_SOURCE 200809L
#endif
#include "common.h"
#include <string.h>
#include <stdlib.h>

#ifdef _WIN32
#include <sys/stat.h>
#define strcasecmp _stricmp
#else
#include <sys/stat.h>
#include <unistd.h>
#include <dirent.h>
#include <strings.h>
#endif

// 简单后缀匹配：支持分号分隔的模式，形如 "*.tmp;*.log"，仅做后缀判断
static int match_suffix(const char* rel_path, const char* patterns) {
    if (!patterns || !*patterns) return 1; // 无过滤
    const char* base = strrchr(rel_path, '/');
    base = base ? base + 1 : rel_path;
    const char* p = patterns;
    size_t name_len = strlen(base);
    while (*p) {
        // 取单个模式
        const char* start = p;
        const char* semi = strchr(p, ';');
        size_t pat_len = semi ? (size_t)(semi - p) : strlen(p);
        // 去除空白
        while (pat_len && (start[0] == ' ' || start[0] == '\t')) { start++; pat_len--; }
        while (pat_len && (start[pat_len-1] == ' ' || start[pat_len-1] == '\t')) pat_len--;
        if (pat_len > 0) {
            // 仅支持以*开头的后缀匹配，或直接后缀文本
            const char* pat = start;
            size_t suf_len = pat_len;
            if (pat[0] == '*') { pat++; suf_len--; }
            if (suf_len <= name_len) {
                if (strcasecmp(base + (name_len - suf_len), pat) == 0) return 0; // 命中则过滤掉
            }
        }
        if (!semi) break;
        p = semi + 1;
    }
    return 1; // 未命中过滤，保留
}

static int is_hidden_file(const char* rel_path) {
    const char* base = strrchr(rel_path, '/');
    base = base ? base + 1 : rel_path;
    return (base[0] == '.');
}

// 前向声明，供 scan_dir_filtered 使用
static void traverse_dir_filtered(const char* src_dir, const char* base,
                                  const FilterOptions* opts,
                                  char*** file_list, int *file_count, int *capacity) {
#ifdef _WIN32
    char search_path[512];
    snprintf(search_path, sizeof(search_path), "%s%s*", src_dir, PATH_SEPARATOR);
    WIN32_FIND_DATAA find_data;
    HANDLE hfind = FindFirstFileA(search_path, &find_data);
    if (hfind == INVALID_HANDLE_VALUE) {
        printf("Failed to open directory: %s\n", src_dir);
        return;
    }
    do {
        if (strcmp(find_data.cFileName, ".") == 0 || strcmp(find_data.cFileName, "..") == 0) continue;
        // 跳过备份目录 .versions
        if ((find_data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && 
            strcmp(find_data.cFileName, ".versions") == 0) {
            continue;
        }
        char path[512];
        snprintf(path, sizeof(path), "%s%s%s", src_dir, PATH_SEPARATOR, find_data.cFileName);
        if (find_data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            traverse_dir_filtered(path, base, opts, file_list, file_count, capacity);
        } else {
            char rel_path[512];
            int base_len = strlen(base);
            strncpy(rel_path, path + base_len, sizeof(rel_path) - 1);
            rel_path[sizeof(rel_path) - 1] = '\0';
            if (rel_path[0] == '\\' || rel_path[0] == '/') {
                memmove(rel_path, rel_path + 1, strlen(rel_path));
            }
            if (opts) {
                if (opts->ignore_hidden && is_hidden_file(rel_path)) goto next_win;
                if (!match_suffix(rel_path, opts->suffix_patterns)) goto next_win;
                // size / mtime filters via _stat
                if (opts->min_size_bytes > 0 || opts->max_size_bytes > 0 ||
                    opts->min_mtime_days > 0 || opts->max_mtime_days > 0) {
                    struct _stat stw;
                    if (_stat(path, &stw) == 0) {
                        time_t now = time(NULL);
                        long long sz = (long long)stw.st_size;
                        long age_sec = (long)(now - stw.st_mtime);
                        if (opts->min_size_bytes > 0 && sz < opts->min_size_bytes) goto next_win;
                        if (opts->max_size_bytes > 0 && sz > opts->max_size_bytes) goto next_win;
                        if (opts->min_mtime_days > 0 && age_sec > opts->min_mtime_days * 86400L) goto next_win;
                        if (opts->max_mtime_days > 0 && age_sec < opts->max_mtime_days * 86400L) goto next_win;
                    }
                }
            }
            if (*file_count >= *capacity) {
                *capacity *= 2;
                *file_list = realloc(*file_list, (*capacity) * sizeof(char*));
            }
            (*file_list)[*file_count] = strdup(rel_path);
            (*file_count)++;
        }
    next_win: ;
    } while (FindNextFileA(hfind, &find_data));
    FindClose(hfind);
#else
    DIR* dir = opendir(src_dir);
    if (dir == NULL) {
        perror("Failed to open directory");
        return;
    }
    struct dirent* entry;
    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) continue;
        char path[512];
        snprintf(path, sizeof(path), "%s%s%s", src_dir, PATH_SEPARATOR, entry->d_name);
        struct stat st;
        if (lstat(path, &st) == -1) continue;
        // 跳过备份目录 .versions
        if (S_ISDIR(st.st_mode) && strcmp(entry->d_name, ".versions") == 0) {
            continue;
        }
        char rel_path[512];
        int base_len = strlen(base);
        strncpy(rel_path, path + base_len, sizeof(rel_path) - 1);
        rel_path[sizeof(rel_path) - 1] = '\0';
        if (rel_path[0] == '\\' || rel_path[0] == '/') {
            memmove(rel_path, rel_path + 1, strlen(rel_path));
        }
        if (S_ISDIR(st.st_mode)) {
            traverse_dir_filtered(path, base, opts, file_list, file_count, capacity);
        } else {
            if (opts) {
                if (opts->ignore_hidden && is_hidden_file(rel_path)) continue;
                if (!match_suffix(rel_path, opts->suffix_patterns)) continue;
                if (opts->min_size_bytes > 0 || opts->max_size_bytes > 0 ||
                    opts->min_mtime_days > 0 || opts->max_mtime_days > 0) {
                    time_t now = time(NULL);
                    long long sz = (long long)st.st_size;
                    long age_sec = (long)(now - st.st_mtime);
                    if (opts->min_size_bytes > 0 && sz < opts->min_size_bytes) continue;
                    if (opts->max_size_bytes > 0 && sz > opts->max_size_bytes) continue;
                    if (opts->min_mtime_days > 0 && age_sec > opts->min_mtime_days * 86400L) continue;
                    if (opts->max_mtime_days > 0 && age_sec < opts->max_mtime_days * 86400L) continue;
                }
            }
            if (*file_count >= *capacity) {
                *capacity *= 2;
                *file_list = realloc(*file_list, (*capacity) * sizeof(char*));
            }
            (*file_list)[*file_count] = strdup(rel_path);
            (*file_count)++;
        }
    }
    closedir(dir);
#endif
}
static void traverse_dir(const char* src_dir, const char* base, char*** file_list, int *file_count, int *capacity) {

//windows系统下的目录遍历
#ifdef _WIN32
    char search_path[512];
    snprintf(search_path, sizeof(search_path), "%s%s*", src_dir, PATH_SEPARATOR);
    //window,使用FindFirstFile和FindNextFile进行目录遍历
    WIN32_FIND_DATAA find_data; // 使用ANSI版本
    HANDLE hfind = FindFirstFileA(search_path, &find_data); 
    if (hfind == INVALID_HANDLE_VALUE) {
        printf("Failed to open directory: %s\n", src_dir);
        return;
    }
    do {
        //跳过"."和".."目录
        if( strcmp(find_data.cFileName, ".") == 0 || strcmp(find_data.cFileName, "..") == 0) {
            continue;
        }
        
        // 跳过备份目录 .versions
        if ((find_data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && 
            strcmp(find_data.cFileName, ".versions") == 0) {
            continue;
        }

        //构建源文件和目标文件的完整路径
        char path[512];
        snprintf(path, sizeof(path), "%s%s%s", src_dir, PATH_SEPARATOR, find_data.cFileName);

        if (find_data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            //如果是目录，调用自身进行递归遍历
            traverse_dir(path, base, file_list, file_count, capacity);
        } else {
            //如果是文件，创建任务并添加到线程池

            //计算相对路径
            char rel_path[512];
            int base_len = strlen(src_dir);
            strncpy(rel_path, path + base_len , sizeof(rel_path) - 1);
            rel_path[sizeof(rel_path) - 1] = '\0';

            if (rel_path[0] == '\\' || rel_path[0] == '/') {
                //去掉开头的路径分隔符
                memmove(rel_path, rel_path + 1, strlen(rel_path));
            }

            if (*file_count >= *capacity ){
                *capacity *= 2;
                *file_list = realloc(*file_list, (*capacity) * sizeof(char*));
            }

            (*file_list)[*file_count] = strdup(rel_path);
            (*file_count) ++;
        }
        
    } while (FindNextFileA(hfind, &find_data));

    FindClose(hfind);
//linux系统下的目录遍历
#else
    DIR* dir = opendir(src_dir);
    if (dir == NULL) {
        perror("Failed to open directory");
        return;
    }

    struct dirent* entry;
    //遍历目录
    while ((entry = readdir(dir)) != NULL) {
        //跳过"."和".."目录
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }

        //构建源文件和目标文件的完整路径
        char path[512];
        snprintf(path, sizeof(path), "%s%s%s", src_dir, PATH_SEPARATOR, entry->d_name);
       
        struct stat st;
        //获取文件属性
        if (lstat(path, &st) == -1) {
            continue;
        }
        // 跳过备份目录 .versions
        if (S_ISDIR(st.st_mode) && strcmp(entry->d_name, ".versions") == 0) {
            continue;
        }

        //计算相对路径
        char rel_path[512];
        int base_len = strlen(src_dir);
        strncpy(rel_path, path + base_len, sizeof(rel_path) - 1);
        rel_path[sizeof(rel_path) - 1] = '\0';

        if (rel_path[0] == '\\' || rel_path[0] == '/') {
            //去掉开头的路径分隔符
            memmove(rel_path, rel_path + 1, strlen(rel_path));
        }

        //如果是目录，调用自身进行递归遍历
        if (S_ISDIR(st.st_mode)) {
            traverse_dir(path, base, file_list, file_count, capacity);
        } else {
            if (*file_count >= *capacity) {
                *capacity *= 2;
                *file_list = realloc(*file_list, (*capacity) * sizeof(char*));
            }

            (*file_list)[*file_count] = strdup(rel_path);
            (*file_count) ++;
        }
    }
    closedir(dir);
#endif
}

//目录扫描外部接口
int scan_dir(const char* path, char***file_list, int* file_count) {
    *file_count = 0;
    int capacity = 32;
    *file_list = malloc(capacity * sizeof(char*));
    if (*file_list == NULL) {
        perror("Failed to allocate memory for file list");
        return -1;
    }
    
    char normalized_path[512];
    strncpy(normalized_path, path, sizeof(normalized_path) - 1);
    normalized_path[sizeof(normalized_path) - 1] = '\0';
    replace_path_separators(normalized_path);
    traverse_dir(normalized_path, normalized_path, file_list, file_count, &capacity);
    return 0;
}

int scan_dir_filtered(const char* path, const FilterOptions* opts, char ***file_list, int* file_count) {
    *file_count = 0;
    int capacity = 32;
    *file_list = malloc(capacity * sizeof(char*));
    if (!*file_list) {
        perror("Failed to allocate memory for file list");
        return -1;
    }
    char normalized_path[512];
    strncpy(normalized_path, path, sizeof(normalized_path) - 1);
    normalized_path[sizeof(normalized_path) - 1] = '\0';
    replace_path_separators(normalized_path);
    traverse_dir_filtered(normalized_path, normalized_path, opts, file_list, file_count, &capacity);
    return 0;
}