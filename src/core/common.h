#ifndef common_h
#define common_h

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
#include <time.h>
#include <errno.h>

//跨平台定义
#ifdef _WIN32
    #include <windows.h>
    #include <direct.h>
    #include <io.h>
    #define PATH_SEPARATOR "\\"
    #define mkdir(path, mode) _mkdir(path)
    #define access _access 
    #define F_OK 0
    #define S_ISDIR(m) ((m) & _S_IFDIR) // 判断是否为目录
    #define S_ISREG(m) ((m) & _S_IFREG) // 判断是否为常规文件
    // 现代编译器已支持标准 snprintf，不需要重定义
#else
    #include <pthread.h>
    #include <unistd.h>
    #include <fcntl.h>
    #include <dirent.h>
    #include <sys/stat.h>
    #include <sys/types.h>
    #define PATH_SEPARATOR "/"
#endif

//任务类型
typedef enum {
    ACTION_COPY,
    ACTION_DELETE,
    ACTION_UPDATE,
    ACTION_EXIT,
    ACTION_STATUS // 状态通知
} WorkType;

// 冲突处理策略（不支持保留两者）
typedef enum {
    CONFLICT_NEWER = 0, // 较新覆盖较旧（默认）
    CONFLICT_LEFT,      // 保留源(Left)覆盖目标(Right)
    CONFLICT_RIGHT      // 保留目标(Right)覆盖源(Left)
} ConflictStrategy;

//任务结构体
typedef struct {
    char src_path[512]; // 源路径
    char dst_path[512]; // 目标路径
    WorkType action; // 任务类型
    int status; // 用于状态通知
} Work;

// 线程池结构体
typedef struct {
    Work* work_queue;    // 任务队列
    int size;            // 队列容量
    int head;            // 队头
    int tail;            // 队尾
    int count;           // 当前任务数
#ifdef _WIN32
    HANDLE* pthreads;     // Windows线程句柄
#else
    pthread_t* pthreads;  // Linux线程ID
#endif
    int pthread_num;      // 线程数量
#ifdef _WIN32
    HANDLE mutex;        // Windows互斥锁
    HANDLE cond;         // Windows条件变量
#else
    pthread_mutex_t mutex; // Linux互斥锁
    pthread_cond_t cond;  // Linux条件变量
#endif
    int isRun;           // 线程是否运行
    int total;     // 总任务数
    int completed; // 已完成任务数
} PthreadPool;

// 日志配置
#define LOG_FILE "syncpro.log"
#define LOG_MAX_LEN 1024

// 函数声明
// 目录扫描
int scan_dir(const char* path, char ***file_list, int* file_count);

// 过滤选项
typedef struct {
    const char* suffix_patterns; // 例如: "*.tmp;*.log;*.bak"，分号分隔；为空则不过滤
    int ignore_hidden;           // 非零则忽略隐藏文件（以 '.' 开头）
    long min_size_bytes;         // 最小大小（字节）；<=0 表示不限制
    long max_size_bytes;         // 最大大小（字节）；<=0 表示不限制
    long min_mtime_days;         // 最近 N 天内修改；<=0 表示不限制
    long max_mtime_days;         // N 天以前修改；<=0 表示不限制
} FilterOptions;

// 带过滤的目录扫描
int scan_dir_filtered(const char* path, const FilterOptions* opts, char ***file_list, int* file_count);
// 差异检测
int detect_diff(const char* src_root, const char* tgt_root, 
               const char** src_files, int src_count, 
               const char** dst_files, int dst_count, 
               Work** work_list, int* work_count);

// 双向差异检测（不传播删除，按策略处理冲突）
int detect_diff_two_way(const char* left_root, const char* right_root,
                       const char** left_files, int left_count,
                       const char** right_files, int right_count,
                       ConflictStrategy strategy,
                       Work** work_list, int* work_count);

// 线程池
PthreadPool* pthread_pool_create(int pthread_num, int queue_size);
int add_work_to_pool(PthreadPool* pool, Work work);
void destroy_thread_pool(PthreadPool* pool);

// 文件操作
int file_copy(const char* src_path, const char* dst_path);
int file_delete(const char* path);
int file_update(const char* src_path, const char* dst_path);
int file_is_modified(const char* src_path, const char* dst_path);
int file_compare_content(const char* src_path, const char* dst_path); // 比较文件内容是否相同，0=相同，1=不同，-1=错误
int file_calculate_hash(const char* file_path, unsigned char hash[16]); // 计算文件MD5哈希，返回0=成功，-1=失败
int file_restore_backup(const char* backup_path, const char* target_path);

// 日志
void write_log(const char* action, const char* src_path, const char* dst_path, int success, int errcode);

// 进度计算
float calculate_progress(PthreadPool* pool);

// 跨平台工具函数
char* path_join(const char* dir, const char* filename);
void replace_path_separators(char* path);

// 运行时上下文（版本保留与任务名）
extern int g_version_keep_days;     // 0 表示禁用
extern char g_task_name[128];       // 任务名（可为空）

// 快照辅助：由文件操作内部调用
int snapshot_existing_file(const char* path);

// 任务配置（最小可用字段）
typedef struct {
    char taskName[128];
    char source[512];
    char target[512];
    int two_way;                 // 0/1
    ConflictStrategy strategy;   // newer/left/right
    char filters[256];           // 后缀模式，如 "*.tmp;*.log"
    int ignore_hidden;           // 0/1
    char schedule[64];           // 例如: manual/every_10_minutes/daily_23_00
    int versionKeepDays;         // 版本保留天数，0 表示不保留
} TaskConfig;

// 保存/加载任务到 tasks/<name>.json
int save_task_config(const TaskConfig* cfg);
int load_task_config(const char* name, TaskConfig* out);

#endif
