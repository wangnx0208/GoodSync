#include "common.h"

// 路径拼接
char* path_join(const char* dir, const char* filename) {
    char* path = malloc(512);
    if (!path) {
        return NULL;
    }
    //拼接路径
    snprintf(path, 512, "%s%s%s", dir, PATH_SEPARATOR, filename);
    return path;
}

// 统一路径分隔符
void replace_path_separators(char* path) {
#ifdef _WIN32
// 将 '/' 替换为 '\'
    for (int i = 0; path[i]; i++) {
        if (path[i] == '/') path[i] = '\\';
    }
#else
// 将 '\' 替换为 '/'
    for (int i = 0; path[i]; i++) {
        if (path[i] == '\\') path[i] = '/';
    }
#endif
}