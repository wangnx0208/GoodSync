#include "common.h"
#ifdef _WIN32
#include <sys/stat.h>
#endif
#include <time.h>

static void make_with_suffix(const char* base_path, const char* side, char* out, size_t out_sz) {
    // Insert suffix before extension: name (side-YYYYmmdd-HHMMSS).ext
    const char* last_slash = strrchr(base_path, PATH_SEPARATOR[0]);
    const char* fname = last_slash ? last_slash + 1 : base_path;
    size_t dir_len = fname - base_path; // includes separator position
    char dir[512] = {0};
    if (dir_len > 0 && dir_len < sizeof(dir)) {
        memcpy(dir, base_path, dir_len);
        dir[dir_len] = '\0';
    }
    const char* dot = strrchr(fname, '.');
    char name[512] = {0};
    char ext[128] = {0};
    if (dot && dot != fname) {
        size_t nlen = (size_t)(dot - fname);
        if (nlen >= sizeof(name)) nlen = sizeof(name) - 1;
        memcpy(name, fname, nlen); name[nlen] = '\0';
        strncpy(ext, dot, sizeof(ext) - 1);
    } else {
        strncpy(name, fname, sizeof(name) - 1);
        ext[0] = '\0';
    }
    char tsbuf[32];
    time_t now = time(NULL);
    struct tm tmv; 
#ifdef _WIN32
    localtime_s(&tmv, &now);
#else
    localtime_r(&now, &tmv);
#endif
    strftime(tsbuf, sizeof(tsbuf), "%Y%m%d-%H%M%S", &tmv);
    char newfname[700];
    snprintf(newfname, sizeof(newfname), "%s (%s-%s)%s", name, side, tsbuf, ext);
    if (dir_len > 0) snprintf(out, out_sz, "%.*s%s%s", (int)dir_len, base_path, newfname, "");
    else snprintf(out, out_sz, "%s", newfname);
    replace_path_separators(out);
}

static int file_in_list(const char* file, const char** file_list, int file_count) {
    // 比较文件名是否在列表中
    for (int i = 0; i < file_count; i++) {
        if (strcmp(file, file_list[i]) == 0) {
            return i;
        }
    }
    return -1;
}

// 获取文件状态，返回0成功，-1失败
static int get_file_stat(const char* path, struct stat* st) {
#ifdef _WIN32
    // Windows 侧使用 _stat
    struct _stat wst;
    if (_stat(path, &wst) != 0) return -1;
    memset(st, 0, sizeof(*st));
    st->st_mtime = wst.st_mtime;
    st->st_size = (off_t)wst.st_size;
    return 0;
#else
    return stat(path, st);
#endif
}

int detect_diff_two_way(const char* left_root, const char* right_root,
                       const char** left_files, int left_count,
                       const char** right_files, int right_count,
                       ConflictStrategy strategy,
                       Work** work_list, int* work_count) {
    *work_count = 0;
    int capacity = 32;
    *work_list = malloc(capacity * sizeof(Work));
    if (!*work_list) {
        perror("malloc");
        return -1;
    }

    // 标记右侧已处理
    int* right_handled = malloc(right_count * sizeof(int));
    if (!right_handled) {
        perror("malloc");
        return -1;
    }
    memset(right_handled, 0, right_count * sizeof(int));

    // 先遍历左侧
    for (int i = 0; i < left_count; ++i) {
        int r_idx = file_in_list(left_files[i], right_files, right_count);
        Work w = (Work){0};
        // 组成两侧完整路径
        snprintf(w.src_path, sizeof(w.src_path), "%s%s%s", left_root, PATH_SEPARATOR, left_files[i]);
        snprintf(w.dst_path, sizeof(w.dst_path), "%s%s%s", right_root, PATH_SEPARATOR, left_files[i]);
        replace_path_separators(w.src_path);
        replace_path_separators(w.dst_path);

        if (r_idx == -1) {
            // 仅左有 -> 复制到右
            w.action = ACTION_COPY;
        } else {
            right_handled[r_idx] = 1;
            // 两边都存在，比较谁更新
            struct stat ls = {0}, rs = {0};
            if (get_file_stat(w.src_path, &ls) == 0 && get_file_stat(w.dst_path, &rs) == 0) {
                if (ls.st_size == rs.st_size && ls.st_mtime == rs.st_mtime) {
                    continue; // 相同，无动作
                }
                // 应用冲突策略
                if (strategy == CONFLICT_LEFT) {
                    w.action = ACTION_UPDATE; // 左覆盖右
                } else if (strategy == CONFLICT_RIGHT) {
                    // 右覆盖左（交换src/dst）
                    char lfull[512];
                    strncpy(lfull, w.src_path, sizeof(lfull));
                    strncpy(w.src_path, w.dst_path, sizeof(w.src_path));
                    strncpy(w.dst_path, lfull, sizeof(w.dst_path));
                    replace_path_separators(w.src_path);
                    replace_path_separators(w.dst_path);
                    w.action = ACTION_UPDATE;
                } else { // CONFLICT_NEWER
                    if (ls.st_mtime > rs.st_mtime) {
                        w.action = ACTION_UPDATE; // 左更新 -> 覆盖右
                    } else if (ls.st_mtime < rs.st_mtime) {
                        // 右更新 -> 反向覆盖左
                        char lfull[512];
                        strncpy(lfull, w.src_path, sizeof(lfull));
                        strncpy(w.src_path, w.dst_path, sizeof(w.src_path));
                        strncpy(w.dst_path, lfull, sizeof(w.dst_path));
                        replace_path_separators(w.src_path);
                        replace_path_separators(w.dst_path);
                        w.action = ACTION_UPDATE;
                    } else {
                        // mtime相等但大小不同：以大小作为次级比较
                        if (ls.st_size > rs.st_size) {
                            w.action = ACTION_UPDATE;
                        } else if (ls.st_size < rs.st_size) {
                            char lfull[512];
                            strncpy(lfull, w.src_path, sizeof(lfull));
                            strncpy(w.src_path, w.dst_path, sizeof(w.src_path));
                            strncpy(w.dst_path, lfull, sizeof(w.dst_path));
                            replace_path_separators(w.src_path);
                            replace_path_separators(w.dst_path);
                            w.action = ACTION_UPDATE;
                        } else {
                            continue;
                        }
                    }
                }
            } else {
                // 取不到stat时，保守更新到对侧
                w.action = ACTION_UPDATE;
            }
        }

        if (*work_count >= capacity) {
            capacity *= 2;
            *work_list = realloc(*work_list, capacity * sizeof(Work));
        }
        (*work_list)[(*work_count)++] = w;
    }

    // 再遍历右侧中左侧没有的（避免重复），右仅有 -> 复制到左
    for (int j = 0; j < right_count; ++j) {
        if (right_handled[j]) continue;
        if (file_in_list(right_files[j], left_files, left_count) == -1) {
            Work w = (Work){0};
            snprintf(w.src_path, sizeof(w.src_path), "%s%s%s", right_root, PATH_SEPARATOR, right_files[j]);
            snprintf(w.dst_path, sizeof(w.dst_path), "%s%s%s", left_root, PATH_SEPARATOR, right_files[j]);
            replace_path_separators(w.src_path);
            replace_path_separators(w.dst_path);
            w.action = ACTION_COPY;
            if (*work_count >= capacity) {
                capacity *= 2;
                *work_list = realloc(*work_list, capacity * sizeof(Work));
            }
            (*work_list)[(*work_count)++] = w;
        }
    }

    free(right_handled);
    return 0;
}

int detect_diff(const char* src_root, const char* tgt_root, 
               const char** src_files, int src_count, 
               const char** dst_files, int dst_count, 
               Work** work_list, int* work_count) {
    *work_count = 0;
    int capacity = 32;
    *work_list = malloc(capacity * sizeof(Work));
    if (*work_list == NULL) {
        perror("malloc");
        return -1;
    }

    int* dst_handled = malloc(dst_count * sizeof(int)); //标记是否已经处理过
    if (dst_handled == NULL) { 
        perror("malloc");
        return -1;
    }
    // 初始化为0，避免未定义行为导致删除检测被跳过
    memset(dst_handled, 0, dst_count * sizeof(int));

    //检查新增和更新文件
    for (int i = 0; i < src_count; i++) {
        int dst_index = file_in_list(src_files[i], dst_files, dst_count);
        Work work = {0};
        
        snprintf(work.src_path, sizeof(work.src_path), "%s%s%s", src_root, PATH_SEPARATOR,src_files[i]);
        snprintf(work.dst_path, sizeof(work.dst_path), "%s%s%s", tgt_root, PATH_SEPARATOR,src_files[i]);

        replace_path_separators(work.src_path);
        replace_path_separators(work.dst_path);

        if (dst_index == -1) {
            //新增文件
            work.action = ACTION_COPY;
        } else {
            //更新文件
            dst_handled[dst_index] = 1;
            if (file_is_modified(work.src_path, work.dst_path) == 1) {
                work.action = ACTION_UPDATE;
            } else {
                continue;
            }
        }

        //动态扩容
        if (*work_count >= capacity) {
            capacity *= 2;
            *work_list = realloc(*work_list, capacity * sizeof(Work));
        }
        (*work_list)[*work_count] = work;
        (*work_count)++;
    }

    //检查删除文件
    for (int i = 0; i < dst_count; i++) {
        if (dst_handled[i]) {
            continue;
        }

        if (file_in_list(dst_files[i], src_files, src_count) == -1) {
            //删除文件
            Work work = {0};    
            snprintf(work.dst_path, sizeof(work.dst_path), "%s%s%s", tgt_root, PATH_SEPARATOR,dst_files[i]);
            replace_path_separators(work.dst_path);
            work.action = ACTION_DELETE;

            //动态扩容
            if (*work_count >= capacity) {
                capacity *= 2;
                *work_list = realloc(*work_list, capacity * sizeof(Work));
            }
            (*work_list)[*work_count] = work;
            (*work_count)++;
        }
    }

    free(dst_handled);
    return 0;
}