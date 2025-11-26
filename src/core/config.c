#include "common.h"
#include <sys/stat.h>
#include <errno.h>

#ifdef _WIN32
#include <direct.h>
#define MKDIR(path, mode) _mkdir(path)
#else
#define MKDIR(path, mode) mkdir(path, mode)
#endif

static int ensure_tasks_dir(void) {
    const char* dir = "tasks";
#ifdef _WIN32
    if (MKDIR(dir, 0755) != 0 && errno != EEXIST) return -1;
#else
    struct stat st;
    if (stat(dir, &st) != 0) {
        if (MKDIR(dir, 0755) != 0) return -1;
    } else if (!S_ISDIR(st.st_mode)) {
        return -1;
    }
#endif
    return 0;
}

int save_task_config(const TaskConfig* cfg) {
    if (!cfg || !*cfg->taskName) return -1;
    if (ensure_tasks_dir() != 0) return -1;
    char path[512];
    snprintf(path, sizeof(path), "tasks/%s.json", cfg->taskName);
    FILE* f = fopen(path, "w");
    if (!f) return -1;
    fprintf(f,
            "{\n"
            "  \"taskName\": \"%s\",\n"
            "  \"source\": \"%s\",\n"
            "  \"target\": \"%s\",\n"
            "  \"two_way\": %d,\n"
            "  \"strategy\": %d,\n"
            "  \"filters\": \"%s\",\n"
            "  \"ignore_hidden\": %d,\n"
            "  \"schedule\": \"%s\",\n"
            "  \"versionKeepDays\": %d\n"
            "}\n",
            cfg->taskName, cfg->source, cfg->target, cfg->two_way, (int)cfg->strategy,
            cfg->filters, cfg->ignore_hidden, cfg->schedule, cfg->versionKeepDays);
    fclose(f);
    return 0;
}

static int json_get_string(const char* json, const char* key, char* out, size_t outsz) {
    char pat[64];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char* p = strstr(json, pat);
    if (!p) return -1;
    p = strchr(p, ':'); if (!p) return -1; p++;
    while (*p && (*p==' '||*p=='\t')) p++;
    if (*p != '"') return -1; p++;
    
    // 复制并处理JSON转义序列
    size_t i = 0;
    while (*p && *p != '"' && i + 1 < outsz) {
        if (*p == '\\' && *(p+1)) {
            // 处理转义序列
            p++;
            switch (*p) {
                case '\\': out[i++] = '\\'; break;
                case '"':  out[i++] = '"';  break;
                case 'n':  out[i++] = '\n'; break;
                case 't':  out[i++] = '\t'; break;
                case 'r':  out[i++] = '\r'; break;
                default:   out[i++] = *p;   break;  // 其他转义按原样
            }
            p++;
        } else {
            out[i++] = *p++;
        }
    }
    out[i] = '\0';
    return 0;
}

static int json_get_int(const char* json, const char* key, int* out) {
    char pat[64];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char* p = strstr(json, pat);
    if (!p) return -1;
    p = strchr(p, ':'); if (!p) return -1; p++;
    while (*p && (*p==' '||*p=='\t')) p++;
    *out = atoi(p);
    return 0;
}

int load_task_config(const char* name, TaskConfig* out) {
    if (!name || !out) return -1;
    char path[512];
    snprintf(path, sizeof(path), "tasks/%s.json", name);
    FILE* f = fopen(path, "r");
    if (!f) return -1;
    char buf[4096];
    size_t n = fread(buf, 1, sizeof(buf)-1, f);
    fclose(f);
    buf[n]='\0';
    memset(out, 0, sizeof(*out));
    strncpy(out->taskName, name, sizeof(out->taskName)-1);
    if (json_get_string(buf, "source", out->source, sizeof(out->source))!=0) return -1;
    if (json_get_string(buf, "target", out->target, sizeof(out->target))!=0) return -1;
    if (json_get_int(buf, "two_way", &out->two_way)!=0) out->two_way=0;
    int strat=0; if (json_get_int(buf, "strategy", &strat)==0) out->strategy=(ConflictStrategy)strat; else out->strategy=CONFLICT_NEWER;
    if (json_get_string(buf, "filters", out->filters, sizeof(out->filters))!=0) out->filters[0]='\0';
    if (json_get_int(buf, "ignore_hidden", &out->ignore_hidden)!=0) out->ignore_hidden=0;
    if (json_get_string(buf, "schedule", out->schedule, sizeof(out->schedule))!=0) strncpy(out->schedule, "manual", sizeof(out->schedule)-1);
    if (json_get_int(buf, "versionKeepDays", &out->versionKeepDays)!=0) out->versionKeepDays=0;
    return 0;
}
