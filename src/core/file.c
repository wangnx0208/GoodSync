#include "common.h"
#ifdef _WIN32
#include <windows.h>
#else
#include <sys/stat.h>
#include <utime.h>
#include <dirent.h>
#endif
#include <time.h>
#include <string.h>
#include <ctype.h>

// 运行时全局
int g_version_keep_days = 0;
char g_task_name[128] = {0};

//创建目录
static int create_dir(const char *path) {
#ifdef _WIN32
    char dir_buf[512];
    strncpy(dir_buf, path, sizeof(dir_buf));
    dir_buf[sizeof(dir_buf)-1] = '\0';
    
    // 统一为反斜杠
    for (char *q = dir_buf; *q; ++q) {
        if (*q == '/') *q = '\\';
    }

    // 简化方案：从头开始，逐级查找\并创建目录
    // 跳过盘符（如 C:\）或 UNC 前缀（\\server\share）
    char *start = dir_buf;
    
    // 检测盘符：C: 或 C:\
    if (isalpha((unsigned char)dir_buf[0]) && dir_buf[1] == ':') {
        start = dir_buf + 2;
        if (*start == '\\') start++;  // 跳过 C:\ 中的 \
    }
    // 检测 UNC 路径 \\server\share\...
    else if (dir_buf[0] == '\\' && dir_buf[1] == '\\') {
        char *p = dir_buf + 2;
        // 跳过 server 名
        p = strchr(p, '\\');
        if (p) {
            p++;  // 跳过 \ 后指向 share
            p = strchr(p, '\\');  // 找到 share 后的 \
            if (p) start = p + 1;
        }
    }
    
    // 从 start 开始逐级创建
    for (char *p = start; *p; p++) {
        if (*p == '\\') {
            *p = '\0';
            if (_mkdir(dir_buf) != 0 && errno != EEXIST) {
                *p = '\\';
                return -1;
            }
            *p = '\\';
        }
    }
    
    // 创建最后一级
    if (_mkdir(dir_buf) != 0 && errno != EEXIST) {
        return -1;
    }
#else
    char dir_buf[512];
    strncpy(dir_buf, path, sizeof(dir_buf));
    for (char *p = dir_buf + 1; *p; p++) {
        if (*p == '/') {
            *p = 0;
            if (mkdir(dir_buf, 0755)!= 0 && errno!= EEXIST) {
                return -1;
            }
            *p = '/';
        }
    }
    //创建最后一个目录
    if (mkdir(dir_buf, 0755)!= 0 && errno!= EEXIST) {
        return -1;
    }
#endif
    return 0;
}

// 将备份文件复制回目标路径（简单恢复）
int file_restore_backup(const char* backup_path, const char* target_path) {
    printf("[RESTORE_DEBUG] Restoring from: %s\n", backup_path ? backup_path : "NULL");
    printf("[RESTORE_DEBUG] Restoring to: %s\n", target_path ? target_path : "NULL");
    int rc = file_copy(backup_path, target_path);
    if (rc == 0) {
        printf("[RESTORE_DEBUG] Restore successful\n");
    } else {
        fprintf(stderr, "[RESTORE_DEBUG] Restore failed, rc=%d\n", rc);
    }
    return rc;
}

// 生成时间戳字符串 YYYYmmdd-HHMMSS
static void make_timestamp(char* out, size_t outsz) {
    time_t now = time(NULL);
    struct tm tmv;
#ifdef _WIN32
    localtime_s(&tmv, &now);
#else
    localtime_r(&now, &tmv);
#endif
    strftime(out, outsz, "%Y%m%d-%H%M%S", &tmv);
}

// 从完整路径提取目录与文件名
static void split_dir_base(const char* path, char* out_dir, size_t dsz, char* out_base, size_t bsz) {
    const char* last_slash = strrchr(path, '/');
#ifdef _WIN32
    const char* last_bslash = strrchr(path, '\\');
    if (!last_slash || (last_bslash && last_bslash > last_slash)) last_slash = last_bslash;
#endif
    if (!last_slash) {
        // no separator
        if (out_dir && dsz) { out_dir[0] = '\0'; }
        if (out_base && bsz) { strncpy(out_base, path, bsz-1); out_base[bsz-1]='\0'; }
        return;
    }
    size_t dlen = (size_t)(last_slash - path);
    if (out_dir && dsz) { size_t n = dlen < dsz-1 ? dlen : dsz-1; memcpy(out_dir, path, n); out_dir[n]='\0'; }
    if (out_base && bsz) { strncpy(out_base, last_slash+1, bsz-1); out_base[bsz-1]='\0'; }
}

// 快照现有文件（在同目录下 .versions/ 下创建 备份文件名：<basename>.<timestamp>.bak）
int snapshot_existing_file(const char* path) {
    if (!path || g_version_keep_days <= 0) {
        return 0;
    }
#ifdef _WIN32
    DWORD attrs = GetFileAttributesA(path);
    if (attrs == INVALID_FILE_ATTRIBUTES || (attrs & FILE_ATTRIBUTE_DIRECTORY)) {
        return 0;
    }
#else
    struct stat st;
    if (stat(path, &st) != 0 || !S_ISREG(st.st_mode)) {
        return 0;
    }
#endif
    char dir[512]={0}, base[256]={0};
    split_dir_base(path, dir, sizeof(dir), base, sizeof(base));
    if (dir[0] == '\0' || base[0] == '\0') return 0;
    
    // 去除dir末尾的路径分隔符
    size_t dir_len = strlen(dir);
    while (dir_len > 0 && (dir[dir_len-1] == '/' || dir[dir_len-1] == '\\')) {
        dir[--dir_len] = '\0';
    }
    
    char vers_dir[700];
    snprintf(vers_dir, sizeof(vers_dir), "%s/.versions", dir);
    replace_path_separators(vers_dir);
    if (create_dir(vers_dir) != 0) {
        // 尝试逐级创建
        if (create_dir(dir) != 0) return -1;
        if (create_dir(vers_dir) != 0) return -1;
    }
    char ts[32]; make_timestamp(ts, sizeof(ts));
    char backup_path[1024];
    snprintf(backup_path, sizeof(backup_path), "%s/%s.%s.bak", vers_dir, base, ts);
    replace_path_separators(backup_path);
    printf("SNAPSHOT %s -> %s\n", path, backup_path);
    if (file_copy(path, backup_path) != 0) {
        fprintf(stderr, "SNAPSHOT_FAILED %s -> %s\n", path, backup_path);
        return -1;
    }
    // 清理过期备份
#ifndef _WIN32
    DIR* d = opendir(vers_dir);
    if (d) {
        struct dirent* ent;
        time_t now = time(NULL);
        while ((ent = readdir(d)) != NULL) {
            if (strcmp(ent->d_name, ".")==0 || strcmp(ent->d_name, "..")==0) continue;
            // 仅清理与该 base 同前缀的 .bak
            size_t bl = strlen(base);
            if (strncmp(ent->d_name, base, bl) != 0) continue;
            char fpath[1024]; snprintf(fpath, sizeof(fpath), "%s/%s", vers_dir, ent->d_name);
            struct stat fs; if (stat(fpath, &fs) != 0) continue;
            long age_days = (long)((now - fs.st_mtime) / 86400);
            if (age_days > g_version_keep_days) {
                remove(fpath);
            }
        }
        closedir(d);
    }
#else
    // Windows: 清理 .versions 下与 base 同前缀的 .bak，超过保留天数删除
    char pattern[1024];
    snprintf(pattern, sizeof(pattern), "%s/%s*.bak", vers_dir, base);
    replace_path_separators(pattern);
    WIN32_FIND_DATAA ffd;
    HANDLE hFind = FindFirstFileA(pattern, &ffd);
    if (hFind != INVALID_HANDLE_VALUE) {
        FILETIME nowft; SYSTEMTIME st; GetSystemTime(&st); SystemTimeToFileTime(&st, &nowft);
        ULARGE_INTEGER now64; now64.LowPart = nowft.dwLowDateTime; now64.HighPart = nowft.dwHighDateTime;
        do {
            if (strcmp(ffd.cFileName, ".")==0 || strcmp(ffd.cFileName, "..")==0) continue;
            char fpath[1024]; snprintf(fpath, sizeof(fpath), "%s/%s", vers_dir, ffd.cFileName);
            replace_path_separators(fpath);
            ULARGE_INTEGER file64; file64.LowPart = ffd.ftLastWriteTime.dwLowDateTime; file64.HighPart = ffd.ftLastWriteTime.dwHighDateTime;
            // 1 day = 100-ns intervals: 86400 * 10^7
            const unsigned long long DAY_100NS = 864000000000ULL;
            unsigned long long age_days = (now64.QuadPart > file64.QuadPart) ? ((now64.QuadPart - file64.QuadPart) / DAY_100NS) : 0ULL;
            if ((long)age_days > g_version_keep_days) {
                DeleteFileA(fpath);
            }
        } while (FindNextFileA(hFind, &ffd));
        FindClose(hFind);
    }
#endif
    return 0;
}

//文件复制
int file_copy(const char* src_path, const char* dst_path) {
    //创建目标目录
    char dir_buf[512];
    strncpy(dir_buf, dst_path, sizeof(dir_buf));
    char *p = strrchr(dir_buf, '/');
    if (p) {
        *p = '\0';
        if (create_dir(dir_buf) != 0) {
            return -1;
        }
    }
#ifdef _WIN32
    if (CopyFile(src_path, dst_path, FALSE) == 0) {
        return -1;
    }
    // 保留源文件时间戳，避免重复更新
    HANDLE hSrc = CreateFileA(src_path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                              NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    HANDLE hDst = CreateFileA(dst_path, FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                              NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hSrc != INVALID_HANDLE_VALUE && hDst != INVALID_HANDLE_VALUE) {
        FILETIME ct, at, mt;
        if (GetFileTime(hSrc, &ct, &at, &mt)) {
            SetFileTime(hDst, &ct, &at, &mt);
        }
    }
    if (hSrc != INVALID_HANDLE_VALUE) CloseHandle(hSrc);
    if (hDst != INVALID_HANDLE_VALUE) CloseHandle(hDst);
#else
    //linux手动复制
    struct stat src_stat;
    if (stat(src_path, &src_stat) < 0) {
        perror("stat src_path");
        return -1;
    }

    int src_fd = open(src_path, O_RDONLY);
    if (src_fd < 0) {
        perror("open src_path");
        return -1;
    }
    int dst_fd = open(dst_path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (dst_fd < 0) {
        perror("open dst_path");
        close(src_fd);
        return -1;
    }
    
    char buf[1024];
    ssize_t read_len;
    while ((read_len = read(src_fd, buf, sizeof(buf))) > 0) {
        if (write(dst_fd, buf, read_len)!= read_len) {
            perror("write dst_path");
            close(src_fd);
            close(dst_fd);
            return -1;
        }
    }
    
    close(src_fd);
    close(dst_fd);

    // 保留源文件的访问/修改时间，避免下一次因 mtime 不同被当作已修改
#if defined(_POSIX_C_SOURCE) && _POSIX_C_SOURCE >= 200809L
    struct timespec times[2];
    times[0] = src_stat.st_atim;
    times[1] = src_stat.st_mtim;
    if (utimensat(AT_FDCWD, dst_path, times, 0) != 0) {
        // 回退到 utime
        struct utimbuf tbuf;
        tbuf.actime = src_stat.st_atime;
        tbuf.modtime = src_stat.st_mtime;
        utime(dst_path, &tbuf);
    }
#else
    struct utimbuf tbuf;
    tbuf.actime = src_stat.st_atime;
    tbuf.modtime = src_stat.st_mtime;
    utime(dst_path, &tbuf);
#endif
#endif
    return 0;
}

//文件删除
int file_delete(const char* path) {
    // 在删除前快照
    snapshot_existing_file(path);
    
#ifdef _WIN32
    if (DeleteFileA(path) == 0) {
        return -1;
    }
#else
    if (remove(path) < 0) {
        return -1;
    }
#endif
    return 0;
}

//文件更新
int file_update(const char* src_path, const char* dst_path) {
    // 在覆盖前快照
    snapshot_existing_file(dst_path);
    // 生成同目录下临时文件路径
    char dir_buf[512];
    strncpy(dir_buf, dst_path, sizeof(dir_buf));
    char *slash = strrchr(dir_buf, '/');
#ifdef _WIN32
    char *bslash = strrchr(dir_buf, '\\');
    if (!slash || (bslash && bslash > slash)) slash = bslash;
#endif
    char base_dir[512] = {0};
    if (slash) {
        size_t dlen = (size_t)(slash - dir_buf);
        if (dlen >= sizeof(base_dir)) dlen = sizeof(base_dir)-1;
        memcpy(base_dir, dir_buf, dlen);
        base_dir[dlen] = '\0';
    } else {
        strncpy(base_dir, ".", sizeof(base_dir)-1);
    }
    char ts[32]; make_timestamp(ts, sizeof(ts));
    char tmp_path[1024];
    snprintf(tmp_path, sizeof(tmp_path), "%s/%s.tmp.%s", base_dir, "fsync", ts);
    replace_path_separators(tmp_path);
    // 复制到临时文件
    if (file_copy(src_path, tmp_path) != 0) {
        remove(tmp_path);
        return -1;
    }
    // 原子替换
#ifdef _WIN32
    if (!MoveFileExA(tmp_path, dst_path, MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileA(tmp_path);
        return -1;
    }
#else
    if (rename(tmp_path, dst_path) != 0) {
        remove(tmp_path);
        return -1;
    }
#endif
    return 0;
}

// 计算文件的简单哈希值（使用FNV-1a算法的变体）
// 返回：0=成功，-1=失败
// hash: 输出16字节哈希值
int file_calculate_hash(const char* file_path, unsigned char hash[16]) {
    FILE *f = fopen(file_path, "rb");
    if (!f) return -1;
    
    // 初始化哈希值（使用FNV-1a的魔数）
    unsigned long long h1 = 14695981039346656037ULL;
    unsigned long long h2 = 14695981039346656037ULL;
    const unsigned long long FNV_PRIME = 1099511628211ULL;
    
    // 读取文件并计算哈希
    const size_t BUFFER_SIZE = 8192;
    unsigned char buffer[8192];
    size_t bytes_read;
    
    while ((bytes_read = fread(buffer, 1, BUFFER_SIZE, f)) > 0) {
        for (size_t i = 0; i < bytes_read; i++) {
            // 交替更新两个哈希值以获得128位哈希
            if (i % 2 == 0) {
                h1 ^= buffer[i];
                h1 *= FNV_PRIME;
            } else {
                h2 ^= buffer[i];
                h2 *= FNV_PRIME;
            }
        }
    }
    
    fclose(f);
    
    // 将两个64位哈希值组合成128位（16字节）
    memcpy(hash, &h1, 8);
    memcpy(hash + 8, &h2, 8);
    
    return 0;
}

// 比较两个文件的内容是否相同
// 返回：0=内容相同，1=内容不同，-1=错误
int file_compare_content(const char* src_path, const char* dst_path) {
    FILE *f1 = fopen(src_path, "rb");
    FILE *f2 = fopen(dst_path, "rb");
    
    if (!f1 || !f2) {
        if (f1) fclose(f1);
        if (f2) fclose(f2);
        return -1;
    }
    
    // 先比较文件大小
    fseek(f1, 0, SEEK_END);
    fseek(f2, 0, SEEK_END);
    long size1 = ftell(f1);
    long size2 = ftell(f2);
    
    if (size1 != size2) {
        fclose(f1);
        fclose(f2);
        return 1; // 大小不同，内容肯定不同
    }
    
    // 重置文件指针
    fseek(f1, 0, SEEK_SET);
    fseek(f2, 0, SEEK_SET);
    
    // 逐块比较内容
    const size_t BUFFER_SIZE = 8192;
    unsigned char buf1[8192];
    unsigned char buf2[8192];
    
    while (!feof(f1) && !feof(f2)) {
        size_t n1 = fread(buf1, 1, BUFFER_SIZE, f1);
        size_t n2 = fread(buf2, 1, BUFFER_SIZE, f2);
        
        if (n1 != n2 || memcmp(buf1, buf2, n1) != 0) {
            fclose(f1);
            fclose(f2);
            return 1; // 内容不同
        }
    }
    
    fclose(f1);
    fclose(f2);
    return 0; // 内容相同
}

//检查文件是否修改  
int file_is_modified(const char* src_path, const char* dst_path) {
#ifdef _WIN32
    WIN32_FILE_ATTRIBUTE_DATA src_data, dst_data;
    if (!GetFileAttributesExA(src_path, GetFileExInfoStandard, &src_data) || 
       !GetFileAttributesExA(dst_path, GetFileExInfoStandard, &dst_data)) {
        return -1;
    }

    // 比较大小和修改时间
    if (src_data.nFileSizeLow != dst_data.nFileSizeLow ||
        src_data.nFileSizeHigh!= dst_data.nFileSizeHigh ||
        src_data.ftLastWriteTime.dwLowDateTime != dst_data.ftLastWriteTime.dwLowDateTime ||
        src_data.ftLastWriteTime.dwHighDateTime!= dst_data.ftLastWriteTime.dwHighDateTime) {
        return 1;
    }
#else
    struct stat src_stat, dst_stat;
    if (stat(src_path, &src_stat) < 0 || stat(dst_path, &dst_stat) < 0) {
        return -1;
    }

    // 比较大小和修改时间
    if (src_stat.st_size != dst_stat.st_size ||
        src_stat.st_mtime != dst_stat.st_mtime) {
        return 1;
    }
#endif
    return 0;
}
