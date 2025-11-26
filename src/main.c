#ifndef _WIN32
#define _POSIX_C_SOURCE 199309L
#endif
#include "common.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <getopt.h>
#include <unistd.h>
#include <time.h>
#endif

//解析命令行参数
static int parse_args(int argc, char* argv[], char** src_dir,
                     char** tgt_dir, int* gui_mode, int* two_way, ConflictStrategy* strategy,
                     const char** suffix_patterns, int* ignore_hidden,
                     const char** save_task_name, const char** run_task_name,
                     int* dry_run, int* list_conflicts,
                     long* min_size_mib, long* max_size_mib,
                     long* min_mtime_days, long* max_mtime_days,
                     const char** schedule_str, int* version_keep_days,
                     const char** report_path,
                     const char** apply_plan_path,
                     const char** restore_src, const char** restore_dst,
                     int* threads_out) {
    *gui_mode = 0;
    *two_way = 0;
    if (strategy) *strategy = CONFLICT_NEWER;
    if (suffix_patterns) *suffix_patterns = NULL;
    if (ignore_hidden) *ignore_hidden = 0;
    if (save_task_name) *save_task_name = NULL;
    if (run_task_name) *run_task_name = NULL;
    if (dry_run) *dry_run = 0;
    if (list_conflicts) *list_conflicts = 0;
    if (min_size_mib) *min_size_mib = 0;
    if (max_size_mib) *max_size_mib = 0;
    if (min_mtime_days) *min_mtime_days = 0;
    if (max_mtime_days) *max_mtime_days = 0;
    if (schedule_str) *schedule_str = NULL;
    if (version_keep_days) *version_keep_days = 0;
    if (report_path) *report_path = NULL;
    if (apply_plan_path) *apply_plan_path = NULL;
    if (restore_src) *restore_src = NULL;
    if (restore_dst) *restore_dst = NULL;
    if (threads_out) *threads_out = 0;
#ifdef _WIN32
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-s") == 0 && i + 1 < argc){
            *src_dir = argv[++i];
        } else if (strcmp(argv[i], "-t") == 0 && i + 1 < argc) {
            *tgt_dir = argv[++i];
        } else if (strcmp(argv[i], "-m") == 0 && i + 1 < argc) {
            const char* m = argv[++i];
            *two_way = (strcmp(m, "two") == 0 || strcmp(m, "two-way") == 0);
        } else if (strcmp(argv[i], "-c") == 0 && i + 1 < argc) {
            const char* c = argv[++i];
            if (strcmp(c, "left") == 0) *strategy = CONFLICT_LEFT;
            else if (strcmp(c, "right") == 0) *strategy = CONFLICT_RIGHT;
            else *strategy = CONFLICT_NEWER;
        } else if (strcmp(argv[i], "-f") == 0 && i + 1 < argc) {
            if (suffix_patterns) *suffix_patterns = argv[++i];
        } else if (strcmp(argv[i], "-H") == 0) {
            if (ignore_hidden) *ignore_hidden = 1;
        } else if (strcmp(argv[i], "-S") == 0 && i + 1 < argc) {
            if (save_task_name) *save_task_name = argv[++i];
        } else if (strcmp(argv[i], "-R") == 0 && i + 1 < argc) {
            if (run_task_name) *run_task_name = argv[++i];
        } else if (strcmp(argv[i], "-g") == 0) {
            *gui_mode = 1;
        } else if (strcmp(argv[i], "-n") == 0) {
            if (dry_run) *dry_run = 1;
        } else if (strcmp(argv[i], "-C") == 0) {
            if (list_conflicts) *list_conflicts = 1;
        } else if (strncmp(argv[i], "--min-size", 10) == 0) {
            const char* v = NULL;
            if (argv[i][10] == '=') v = argv[i] + 11; else if (i + 1 < argc) v = argv[++i];
            if (v && min_size_mib) *min_size_mib = atol(v);
        } else if (strncmp(argv[i], "--max-size", 10) == 0) {
            const char* v = NULL;
            if (argv[i][10] == '=') v = argv[i] + 11; else if (i + 1 < argc) v = argv[++i];
            if (v && max_size_mib) *max_size_mib = atol(v);
        } else if (strncmp(argv[i], "--min-mtime", 11) == 0) {
            const char* v = NULL;
            if (argv[i][11] == '=') v = argv[i] + 12; else if (i + 1 < argc) v = argv[++i];
            if (v && min_mtime_days) *min_mtime_days = atol(v);
        } else if (strncmp(argv[i], "--max-mtime", 11) == 0) {
            const char* v = NULL;
            if (argv[i][11] == '=') v = argv[i] + 12; else if (i + 1 < argc) v = argv[++i];
            if (v && max_mtime_days) *max_mtime_days = atol(v);
        } else if (strncmp(argv[i], "--schedule", 10) == 0) {
            const char* v = NULL;
            if (argv[i][10] == '=') v = argv[i] + 11; else if (i + 1 < argc) v = argv[++i];
            if (v && schedule_str) *schedule_str = v;
        } else if (strncmp(argv[i], "--version-keep-days", 20) == 0) {
            const char* v = NULL;
            if (argv[i][20] == '=') v = argv[i] + 21; else if (i + 1 < argc) v = argv[++i];
            if (v && version_keep_days) *version_keep_days = atoi(v);
        } else if (strncmp(argv[i], "--report", 8) == 0) {
            const char* v = NULL;
            if (argv[i][8] == '=') v = argv[i] + 9; else if (i + 1 < argc) v = argv[++i];
            if (v && report_path) *report_path = v;
        } else if (strncmp(argv[i], "--apply-plan", 12) == 0) {
            const char* v = NULL;
            if (argv[i][12] == '=') v = argv[i] + 13; else if (i + 1 < argc) v = argv[++i];
            if (v && apply_plan_path) *apply_plan_path = v;
        } else if (strncmp(argv[i], "--restore", 9) == 0) {
            const char* v = NULL;
            if (argv[i][9] == '=') v = argv[i] + 10; else if (i + 1 < argc) v = argv[++i];
            if (v && restore_src) *restore_src = v;
        } else if (strcmp(argv[i], "--to") == 0 && i + 1 < argc) {
            if (restore_dst) *restore_dst = argv[++i];
        } else if (strncmp(argv[i], "--threads", 9) == 0) {
            const char* v = NULL;
            if (argv[i][9] == '=') v = argv[i] + 10; else if (i + 1 < argc) v = argv[++i];
            if (v && threads_out) *threads_out = atoi(v);
        } else {
            printf("Usage: %s -s <source_dir> -t <target_dir> [-m one|two] [-c newer|left|right] [-f patterns] [-H] [-S name] [-R name] [-g]\n", argv[0]);
            return -1;
        }
    }
#else 
    int opt;
    static struct option long_options[] = {
        {"min-size", required_argument, 0, 1},
        {"max-size", required_argument, 0, 2},
        {"min-mtime", required_argument, 0, 3},
        {"max-mtime", required_argument, 0, 4},
        {"schedule", required_argument, 0, 5},
        {"version-keep-days", required_argument, 0, 6},
        {"report", required_argument, 0, 7},
        {"apply-plan", required_argument, 0, 8},
        {"restore", required_argument, 0, 9},
        {"threads", required_argument, 0, 10},
        {"to", required_argument, 0, 11},
        {0, 0, 0, 0}
    };
    int long_index = 0;
    while ((opt = getopt_long(argc, argv, "s:t:m:c:f:HS:R:gnC", long_options, &long_index)) != -1) {
        switch (opt) {
            case 's' : *src_dir = optarg;
            break;
            case 't' : *tgt_dir = optarg;
            break;
            case 'm' :
                *two_way = (strcmp(optarg, "two") == 0 || strcmp(optarg, "two-way") == 0);
            break;
            case 'c' :
                if (strategy) {
                    if (strcmp(optarg, "left") == 0) *strategy = CONFLICT_LEFT;
                    else if (strcmp(optarg, "right") == 0) *strategy = CONFLICT_RIGHT;
                    else *strategy = CONFLICT_NEWER;
                }
            break;
            case 'f' :
                if (suffix_patterns) *suffix_patterns = optarg;
            break;
            case 'H' :
                if (ignore_hidden) *ignore_hidden = 1;
            break;
            case 'S' :
                if (save_task_name) *save_task_name = optarg;
            break;
            case 'R' :
                if (run_task_name) *run_task_name = optarg;
            break;
            case 'g' : *gui_mode = 1;
            break;
            case 'n' : if (dry_run) *dry_run = 1; break;
            case 'C' : if (list_conflicts) *list_conflicts = 1; break;
            case 1: if (min_size_mib) *min_size_mib = atol(optarg); break;
            case 2: if (max_size_mib) *max_size_mib = atol(optarg); break;
            case 3: if (min_mtime_days) *min_mtime_days = atol(optarg); break;
            case 4: if (max_mtime_days) *max_mtime_days = atol(optarg); break;
            case 5: if (schedule_str) *schedule_str = optarg; break;
            case 6: if (version_keep_days) *version_keep_days = atoi(optarg); break;
            case 7: if (report_path) *report_path = optarg; break;
            case 8: if (apply_plan_path) *apply_plan_path = optarg; break;
            case 9: if (restore_src) *restore_src = optarg; break;
            case 10: if (threads_out) *threads_out = atoi(optarg); break;
            case 11: if (restore_dst) *restore_dst = optarg; break;
            default:
                fprintf(stderr, "Usage: %s -s <source_dir> -t <target_dir> [-m one|two] [-c newer|left|right] [-f patterns] [-H] [-S name] [-R name] [-g] [-n] [-C]\n", argv[0]);
                return -1;
        }
    }
#endif
    // 不在此处强制校验 src/tgt，主流程按模式检查
    return 0;
}

// 解析执行计划（极简 JSON 解析，与 config.c 相同风格）：
// 期望 items 数组内元素：
//  - { "action":"NEW|MOD|DEL", "src":"...", "dst":"..." }
//  - 或 { "action":"DEL", "path":"..." }
static int json_get_field(const char* p, const char* key, char* out, size_t outsz) {
    char pat[64]; snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char* q = strstr(p, pat); if (!q) return -1; q = strchr(q, ':'); if (!q) return -1; q++;
    while (*q && (*q==' '||*q=='\t')) q++;
    if (*q=='"') { q++; size_t i=0; while (*q && *q!='"' && i+1<outsz) out[i++]=*q++; out[i]='\0'; return 0; }
    return -1;
}

static int parse_plan_json(const char* path, Work** out_list, int* out_count) {
    *out_list = NULL; *out_count = 0;
    FILE* f = fopen(path, "r"); if (!f) return -1;
    char* buf = NULL; long len=0; fseek(f, 0, SEEK_END); len = ftell(f); fseek(f, 0, SEEK_SET);
    buf = (char*)malloc(len+1); if (!buf){ fclose(f); return -1; }
    size_t n=fread(buf,1,len,f); buf[n]='\0'; fclose(f);
    // 找到 items 数组开始
    const char* items = strstr(buf, "\"items\""); if (!items){ free(buf); return -1; }
    const char* p = strchr(items, '['); if (!p){ free(buf); return -1; }
    int cap = 32; Work* list = (Work*)malloc(sizeof(Work)*cap); if (!list){ free(buf); return -1; }
    while ((p = strchr(p, '{')) != NULL) {
        const char* end = strchr(p, '}'); if (!end) break;
        char action[8]={0}, src[512]={0}, dst[512]={0}, path_only[512]={0};
        json_get_field(p, "action", action, sizeof(action));
        json_get_field(p, "src", src, sizeof(src));
        json_get_field(p, "dst", dst, sizeof(dst));
        if (json_get_field(p, "path", path_only, sizeof(path_only))==0) {
            // 单路径（DEL）
        }
        Work w; memset(&w, 0, sizeof(w));
        if (strcmp(action, "NEW")==0 || strcmp(action, "MOD")==0) {
            strncpy(w.src_path, src, sizeof(w.src_path)-1);
            strncpy(w.dst_path, dst, sizeof(w.dst_path)-1);
            w.action = (strcmp(action, "NEW")==0) ? ACTION_COPY : ACTION_UPDATE;
        } else if (strcmp(action, "DEL")==0) {
            const char* pth = (path_only[0] ? path_only : dst);
            strncpy(w.dst_path, pth, sizeof(w.dst_path)-1);
            w.action = ACTION_DELETE;
        } else {
            p = end+1; continue;
        }
        replace_path_separators(w.src_path);
        replace_path_separators(w.dst_path);
        if (*out_count >= cap) { cap*=2; list = (Work*)realloc(list, sizeof(Work)*cap); }
        list[(*out_count)++] = w;
        p = end+1;
    }
    *out_list = list;
    free(buf);
    return 0;
}

//主函数
int main(int argc, char *argv[]) {
    char* src_dir = NULL;
    char* tgt_dir = NULL;
    int gui_mode = 0;
    int two_way = 0;
    ConflictStrategy strategy = CONFLICT_NEWER;
    const char* suffix_patterns = NULL;
    int ignore_hidden = 0;
    const char* save_task_name = NULL;
    const char* run_task_name = NULL;
    int dry_run = 0;
    int list_conflicts = 0;
    long min_size_mib = 0, max_size_mib = 0;
    long min_mtime_days = 0, max_mtime_days = 0;
    const char* schedule_str = NULL;
    int version_keep_days = 0;
    const char* report_path = NULL;
    const char* apply_plan_path = NULL;
    const char* restore_src = NULL;
    const char* restore_dst = NULL;
    //解析命令行参数
    int threads = 0;
    static TaskConfig task_cfg;  // 静态变量，避免悬空指针
    if (parse_args(argc, argv, &src_dir, &tgt_dir, &gui_mode, &two_way, &strategy,
                   &suffix_patterns, &ignore_hidden,
                   &save_task_name, &run_task_name,
                   &dry_run, &list_conflicts,
                   &min_size_mib, &max_size_mib,
                   &min_mtime_days, &max_mtime_days,
                   &schedule_str, &version_keep_days,
                   &report_path,
                   &apply_plan_path,
                   &restore_src, &restore_dst,
                   &threads) !=0) {
        return -1;
    }

    // 若通过 CLI 指定了版本保留天数，则应用到运行时全局（在未加载任务或作为默认值时生效）
    if (version_keep_days > 0) {
        g_version_keep_days = version_keep_days;
    }

    // 恢复模式：--restore backup_file --to target_file
    if (restore_src && *restore_src && restore_dst && *restore_dst) {
        if (file_restore_backup(restore_src, restore_dst) != 0) {
            fprintf(stderr, "Restore failed: %s -> %s\n", restore_src, restore_dst);
            return -1;
        }
        printf("Restored: %s -> %s\n", restore_src, restore_dst);
        return 0;
    }

    // 运行已保存任务：加载配置覆盖当前参数
    if (run_task_name && *run_task_name) {
        if (load_task_config(run_task_name, &task_cfg) != 0) {
            fprintf(stderr, "Failed to load task '%s'\n", run_task_name);
            return -1;
        }
        src_dir = task_cfg.source;
        tgt_dir = task_cfg.target;
        two_way = task_cfg.two_way;
        strategy = task_cfg.strategy;
        suffix_patterns = (task_cfg.filters[0] ? task_cfg.filters : NULL);
        ignore_hidden = task_cfg.ignore_hidden;
        // apply version keep days and task name
        g_version_keep_days = task_cfg.versionKeepDays;
        strncpy(g_task_name, task_cfg.taskName, sizeof(g_task_name)-1);
    }

    // 保存任务配置并退出
    if (save_task_name && *save_task_name) {
        TaskConfig cfg; memset(&cfg, 0, sizeof(cfg));
        strncpy(cfg.taskName, save_task_name, sizeof(cfg.taskName)-1);
        if (src_dir) strncpy(cfg.source, src_dir, sizeof(cfg.source)-1);
        if (tgt_dir) strncpy(cfg.target, tgt_dir, sizeof(cfg.target)-1);
        cfg.two_way = two_way;
        cfg.strategy = strategy;
        if (suffix_patterns) strncpy(cfg.filters, suffix_patterns, sizeof(cfg.filters)-1);
        cfg.ignore_hidden = ignore_hidden;
        // extended fields (use CLI if provided, else defaults)
        if (schedule_str && *schedule_str) strncpy(cfg.schedule, schedule_str, sizeof(cfg.schedule)-1);
        else strncpy(cfg.schedule, "manual", sizeof(cfg.schedule)-1);
        cfg.versionKeepDays = version_keep_days;
        if (save_task_config(&cfg) != 0) {
            fprintf(stderr, "Failed to save task '%s'\n", save_task_name);
            return -1;
        }
        printf("Task '%s' saved.\n", save_task_name);
        return 0;
    }
    
    // 若提供执行计划，则直接按计划构建 work_list
    Work* work_list = NULL; int work_count = 0; int diff_rc = 0;
    if (apply_plan_path && *apply_plan_path) {
        if (parse_plan_json(apply_plan_path, &work_list, &work_count) != 0) {
            fprintf(stderr, "Failed to parse plan %s\n", apply_plan_path);
            return -1;
        }
    }

    //扫描目录（无计划时）
    char **src_files = NULL;
    char **tgt_files = NULL;
    int src_count = 0, tgt_count = 0;
    if (!(apply_plan_path && *apply_plan_path)) {
        printf("Scanning source directory...\n");
    FilterOptions fopts;
    fopts.suffix_patterns = suffix_patterns;
    fopts.ignore_hidden = ignore_hidden;
    fopts.min_size_bytes = (min_size_mib > 0 ? (long)min_size_mib * 1024L * 1024L : 0);
    fopts.max_size_bytes = (max_size_mib > 0 ? (long)max_size_mib * 1024L * 1024L : 0);
    fopts.min_mtime_days = (min_mtime_days > 0 ? min_mtime_days : 0);
    fopts.max_mtime_days = (max_mtime_days > 0 ? max_mtime_days : 0);
    int use_filter = (suffix_patterns != NULL) || (ignore_hidden != 0) ||
                     (fopts.min_size_bytes > 0) || (fopts.max_size_bytes > 0) ||
                     (fopts.min_mtime_days > 0) || (fopts.max_mtime_days > 0);
    if ((!use_filter && (scan_dir(src_dir, &src_files, &src_count) != 0 || 
                         scan_dir(tgt_dir, &tgt_files, &tgt_count) != 0)) ||
        (use_filter && (scan_dir_filtered(src_dir, &fopts, &src_files, &src_count) != 0 ||
                        scan_dir_filtered(tgt_dir, &fopts, &tgt_files, &tgt_count) != 0))) {
            return -1;
    }
    }

    //检测差异（无计划时）
    if (!(apply_plan_path && *apply_plan_path)) {
        printf("Detecting differences...\n");
        if (two_way) {
            diff_rc = detect_diff_two_way(src_dir, tgt_dir, (const char**)src_files, src_count,
                                          (const char**)tgt_files, tgt_count,
                                          strategy,
                                          &work_list, &work_count);
        } else {
            diff_rc = detect_diff(src_dir, tgt_dir, (const char**)src_files, src_count,
                                  (const char**)tgt_files, tgt_count,
                                  &work_list, &work_count);
        }
        if (diff_rc != 0) { return -1; }
    }

    // 仅列出冲突并退出（只适用于双向）
    if (two_way && list_conflicts) {
        // 冲突判定：两侧都存在且哈希值不同
        for (int i = 0; i < src_count; ++i) {
            int j_idx = -1;
            for (int j = 0; j < tgt_count; ++j) {
                if (strcmp(src_files[i], tgt_files[j]) == 0) { j_idx = j; break; }
            }
            if (j_idx == -1) continue;
            
            char lfull[512] = {0};
            char rfull[512] = {0};
            snprintf(lfull, sizeof(lfull), "%s%s%s", src_dir, PATH_SEPARATOR, src_files[i]);
            snprintf(rfull, sizeof(rfull), "%s%s%s", tgt_dir, PATH_SEPARATOR, tgt_files[j_idx]);
            replace_path_separators(lfull);
            replace_path_separators(rfull);
            
            // 使用哈希值比较文件内容
            unsigned char hash1[16] = {0};
            unsigned char hash2[16] = {0};
            
            if (file_calculate_hash(lfull, hash1) == 0 && 
                file_calculate_hash(rfull, hash2) == 0) {
                // 比较哈希值
                if (memcmp(hash1, hash2, 16) != 0) {
                    // 哈希不同，报告冲突
                    printf("[CONFLICT] %s | %s\n", lfull, rfull);
                }
            }
        }
        // 释放资源
        for (int i = 0; i < src_count; i++) free(src_files[i]);
        for (int i = 0; i < tgt_count; i++) free(tgt_files[i]);
        free(src_files); free(tgt_files); free(work_list);
        return 0;
    }
    

    if (work_count == 0) {
        printf("Directories are already synchronized.\n");
        //释放资源
        for (int i = 0; i < src_count; i++) {
            free(src_files[i]);
        }
        for (int i = 0; i < tgt_count; i++) {
            free(tgt_files[i]);
        }
        free(src_files);
        free(tgt_files);
        return 0;
    }

    // 干跑预览：仅打印计划操作并退出
    if (dry_run) {
        // optional JSON report
        if (report_path && *report_path) {
            FILE* rf = fopen(report_path, "w");
            if (rf) {
                fprintf(rf, "{\n  \"total\": %d,\n  \"items\": [\n", work_count);
                for (int i = 0; i < work_count; ++i) {
                    Work *w = &work_list[i];
                    const char* action = (w->action == ACTION_COPY) ? "NEW" : (w->action == ACTION_UPDATE) ? "MOD" : (w->action == ACTION_DELETE) ? "DEL" : "UNK";
                    if (w->action == ACTION_DELETE) {
                        fprintf(rf, "    { \"action\": \"%s\", \"path\": \"%s\" }%s\n", action, w->dst_path, (i==work_count-1? "" : ","));
                    } else {
                        fprintf(rf, "    { \"action\": \"%s\", \"src\": \"%s\", \"dst\": \"%s\" }%s\n", action, w->src_path, w->dst_path, (i==work_count-1? "" : ","));
                    }
                }
                fprintf(rf, "  ]\n}\n");
                fclose(rf);
                printf("Report written to %s\n", report_path);
            } else {
                fprintf(stderr, "Failed to write report to %s\n", report_path);
            }
        }
        for (int i = 0; i < work_count; ++i) {
            Work *w = &work_list[i];
            const char* tag = (w->action == ACTION_COPY) ? "NEW" : (w->action == ACTION_UPDATE) ? "MOD" : (w->action == ACTION_DELETE) ? "DEL" : "UNK";
            if (w->action == ACTION_DELETE) {
                printf("[%s] %s\n", tag, w->dst_path);
            } else {
                printf("[%s] %s -> %s\n", tag, w->src_path, w->dst_path);
            }
        }
        // 释放资源
        for (int i = 0; i < src_count; i++) free(src_files[i]);
        for (int i = 0; i < tgt_count; i++) free(tgt_files[i]);
        free(src_files); free(tgt_files); free(work_list);
        return 0;
    }

    //创建线程池并执行任务
    int thread_num = (threads > 0 ? threads : 4);
    PthreadPool* pool = pthread_pool_create(thread_num, 32);
    if (!pool) {
        return -1;
    }

    printf("Starting synchronization...\n");
    //执行任务
    for (int i = 0; i < work_count; i++) {
        add_work_to_pool(pool, work_list[i]);
    }

    //等待线程池完成
    int loop_count = 0;
    const int MAX_LOOPS = 300;  // 30秒超时（100ms * 300）
    
    while (loop_count < MAX_LOOPS) {
        float progress = calculate_progress(pool);
        
        // 正常退出条件：进度达到100%
        if (progress >= 100.0f) {
            break;
        }
        
        // 额外安全退出：completed >= total
        if (pool->completed >= pool->total && pool->total > 0) {
            break;
        }
        
        loop_count++;
#ifdef _WIN32
        Sleep(100);
#else
        struct timespec ts;
        ts.tv_sec = 0;
        ts.tv_nsec = 100000000L; // 100ms
        nanosleep(&ts, NULL);
#endif
    }
    
    if (loop_count >= MAX_LOOPS) {
        fprintf(stderr, "Warning: Sync timeout after 30s\n");
    }

    //清理资源
    destroy_thread_pool(pool);
    for (int i = 0; i < src_count; i++) {
        free(src_files[i]);
    }
    for (int i = 0; i < tgt_count; i++) {
        free(tgt_files[i]);
    }
    free(src_files);
    free(tgt_files);
    free(work_list);

    printf("Synchronization completed.\n");
    return 0;
}
