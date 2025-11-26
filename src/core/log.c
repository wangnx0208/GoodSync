#include "common.h"

//日志锁 
#ifdef _WIN32
static HANDLE log_mutex = NULL;
static void init_log_mutex(void) {
    if (log_mutex == NULL) {
        log_mutex = CreateMutex(NULL, FALSE, NULL);
    }
}
#else
pthread_mutex_t log_mutex = PTHREAD_MUTEX_INITIALIZER;
#endif

//日志文件
void write_log(const char* action, const char* src_path,
               const char* dst_path, int success, int errcode) {
#ifdef _WIN32
    init_log_mutex();
    WaitForSingleObject(log_mutex, INFINITE);
#else
    pthread_mutex_lock(&log_mutex);
#endif
    
    //获取当前时间
    time_t now = time(NULL);
    struct tm* t = localtime(&now);
    char time_buf[64];
    strftime(time_buf, sizeof(time_buf), "%Y-%m-%d %H:%M:%S", t);

    //打开日志文件
    FILE* log_file = fopen(LOG_FILE, "a+");

    if (!log_file) {
#ifdef _WIN32
        ReleaseMutex(log_mutex);
#else
        pthread_mutex_unlock(&log_mutex);
#endif
        return;
    }

    //写入日志
    const char* note = "-";
#ifndef _WIN32
    if (success != 0 && errcode) note = strerror(errcode);
#endif
    if (strcmp(action, "delete") == 0) {
        fprintf(log_file, "%s [%s] %s %s | code=%d | note=%s\n",
                time_buf, action, dst_path,
                success == 0 ? "SUCCESS" : "FAILURE", success, note);
    } else {
        fprintf(log_file, "%s [%s] %s -> %s %s | code=%d | note=%s\n",
                time_buf, action, src_path, dst_path,
                success == 0 ? "SUCCESS" : "FAILURE", success, note);
    }

    fclose(log_file);
#ifdef _WIN32
    ReleaseMutex(log_mutex);
#else
    pthread_mutex_unlock(&log_mutex);
#endif
}