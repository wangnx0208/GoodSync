#include "common.h"

#ifdef _WIN32
DWORD WINAPI ThreadFunc(LPVOID arg) {
#else
void* pthread_worker(void* arg) {
#endif
    PthreadPool* pool = (PthreadPool*)arg; 
    while (pool->isRun) {
#ifdef _WIN32
        WaitForSingleObject(pool->mutex, INFINITE);
#else
        pthread_mutex_lock(&pool->mutex);
#endif
        //等待任务
        while (pool->count == 0 && pool->isRun) {
#ifdef _WIN32
            ReleaseMutex(pool->mutex);
            WaitForSingleObject(pool->cond, INFINITE);
            WaitForSingleObject(pool->mutex, INFINITE);
#else
            pthread_cond_wait(&pool->cond, &pool->mutex);
#endif
        }
        if (!pool->isRun && pool->count == 0) {
#ifdef _WIN32
            ReleaseMutex(pool->mutex);
#else
            pthread_mutex_unlock(&pool->mutex);
#endif
            break;
        }
        //获取任务
        Work work = pool->work_queue[pool->head];
        pool->head = (pool->head + 1) % pool->size;
        pool->count--;

#ifdef _WIN32
        ReleaseMutex(pool->mutex);
#else
        pthread_mutex_unlock(&pool->mutex);
#endif

        //执行任务
        int success = 0;
        int errcode = 0;
        char action_str[100];
        const char* tag = NULL;
        switch (work.action) {
            case ACTION_COPY:
                strncpy(action_str, "copy", sizeof(action_str) - 1);
                action_str[sizeof(action_str) - 1] = '\0'; 
                success = file_copy(work.src_path, work.dst_path);
                if (success != 0) errcode = errno;
                tag = "NEW";
                break;
            case ACTION_DELETE:
                strncpy(action_str, "delete", sizeof(action_str) - 1);
                action_str[sizeof(action_str) - 1] = '\0'; 
                success = file_delete(work.dst_path);
                if (success != 0) errcode = errno;
                tag = "DEL";
                break;
            case ACTION_UPDATE:
                strncpy(action_str, "update", sizeof(action_str) - 1);
                action_str[sizeof(action_str) - 1] = '\0'; 
                success = file_update(work.src_path, work.dst_path);
                if (success != 0) errcode = errno;
                tag = "MOD";
                break;
            default:
                success = -1;
                break;
        }
        if (tag != NULL) {
            const char* out_path = work.dst_path;
            printf("[%s] %s\n", tag, out_path);
            fflush(stdout);
        }
        //更新进度
#ifdef _WIN32
        WaitForSingleObject(pool->mutex, INFINITE);
#else
        pthread_mutex_lock(&pool->mutex);
#endif
        pool->completed++;
#ifdef _WIN32
        ReleaseMutex(pool->mutex);
#else
        pthread_mutex_unlock(&pool->mutex);
#endif
        // 输出精确进度，便于 GUI 解析
        printf("PROGRESS %d/%d\n", pool->completed, pool->total);
        fflush(stdout);
        write_log(action_str, work.src_path, work.dst_path, success, errcode);
    }   
#ifdef _WIN32
    return 0;
#else
    return NULL;
#endif
}

//创建线程池
PthreadPool* pthread_pool_create(int pthread_num, int queue_size) {
    PthreadPool* pool = (PthreadPool*)malloc(sizeof(PthreadPool));
    if (!pool) {
        perror("malloc");
        return NULL;
    }

    //初始化任务队列
    pool->size = queue_size;
    pool->work_queue = (Work*)malloc(sizeof(Work) * queue_size); 
    if (!pool->work_queue) { 
        perror("malloc");
        free(pool);
        return NULL;
    }
    pool->head = 0;
    pool->tail = 0;
    pool->count = 0;

    pool->total = 0; 
    pool->completed = 0; 

    //初始化线程
    pool->pthread_num = pthread_num;
#ifdef _WIN32
    pool->pthreads = (HANDLE*)malloc(sizeof(HANDLE) * pthread_num);
#else
    pool->pthreads = (pthread_t*)malloc(sizeof(pthread_t) * pthread_num);
#endif
    if (!pool->pthreads) {
        perror("malloc");
        free(pool->work_queue); 
        free(pool);
        return NULL;
    }
    //初始化同步对象
#ifdef _WIN32
    pool->mutex = CreateMutex(NULL, FALSE, NULL);
    pool->cond = CreateEvent(NULL, TRUE, FALSE, NULL);  // TRUE=手动重置，用于广播
#else
    pthread_mutex_init(&pool->mutex, NULL);
    pthread_cond_init(&pool->cond, NULL);
#endif

    //初始化线程池
    pool->isRun = 1; 

    //创建线程
    for (int i = 0; i < pthread_num; i++) {
#ifdef _WIN32
        pool->pthreads[i] = CreateThread(NULL, 0, ThreadFunc, pool, 0, NULL); 
        if (pool->pthreads[i] == NULL) {
#else
        if (pthread_create(&pool->pthreads[i], NULL, pthread_worker, pool) != 0) {
#endif
            //创建失败，释放资源
            pool->isRun = 0;
#ifdef _WIN32
            SetEvent(pool->cond);
            for (int j = 0; j < i; j++) {
                WaitForSingleObject(pool->pthreads[j], INFINITE);
                CloseHandle(pool->pthreads[j]);
            }
            CloseHandle(pool->mutex);
            CloseHandle(pool->cond);
#else
            pthread_cond_broadcast(&pool->cond);
            for (int j = 0; j < i; j++) {
                pthread_join(pool->pthreads[j], NULL);
            }
            pthread_mutex_destroy(&pool->mutex);
            pthread_cond_destroy(&pool->cond);
#endif
            free(pool->pthreads); 
            free(pool->work_queue); 
            free(pool);
            return NULL;
        }
    }
    return pool;
}

//添加任务到线程池
int add_work_to_pool(PthreadPool* pool, Work work) {
    if(!pool || !pool->isRun) {
        return -1;
    }

#ifdef _WIN32
    WaitForSingleObject(pool->mutex, INFINITE);
#else
    pthread_mutex_lock(&pool->mutex);
#endif
    //判断队列是否已满
    if (pool->count == pool->size) {
#ifdef _WIN32
        ReleaseMutex(pool->mutex);
#else
        pthread_mutex_unlock(&pool->mutex);
#endif
        return -1;
    }

    //添加任务到队列
    pool->work_queue[pool->tail] = work; 
    pool->tail = (pool->tail + 1) % pool->size;
    pool->count++;
    pool->total++;
#ifdef _WIN32
    ReleaseMutex(pool->mutex);
    SetEvent(pool->cond);
#else
    pthread_cond_signal(&pool->cond);
    pthread_mutex_unlock(&pool->mutex);
#endif
    return 0;
}

//销毁线程池
void destroy_thread_pool(PthreadPool* pool) {
    if(!pool) {
        return;
    }
#ifdef _WIN32
    WaitForSingleObject(pool->mutex, INFINITE);
#else
    pthread_mutex_lock(&pool->mutex);
#endif
    pool->isRun = 0;
#ifdef _WIN32
    SetEvent(pool->cond);
    ReleaseMutex(pool->mutex);
#else
    pthread_cond_broadcast(&pool->cond);
    pthread_mutex_unlock(&pool->mutex);
#endif

    //等待线程退出
    for (int i = 0; i < pool->pthread_num; i++) {
#ifdef _WIN32
        WaitForSingleObject(pool->pthreads[i], INFINITE);
        CloseHandle(pool->pthreads[i]);
#else
        pthread_join(pool->pthreads[i], NULL);
#endif
    }

    //释放资源
    free(pool->work_queue);
    free(pool->pthreads);
#ifdef _WIN32
    CloseHandle(pool->mutex);
    CloseHandle(pool->cond);
#else
    pthread_mutex_destroy(&pool->mutex);
    pthread_cond_destroy(&pool->cond);
#endif
    free(pool);
}

//计算进度
float calculate_progress(PthreadPool* pool) {
    if (!pool) {
        return 0;
    }
    if (pool->total == 0) {
        return 100.0f;  // 没有任务时视为100%完成
    }
#ifdef _WIN32
    WaitForSingleObject(pool->mutex, INFINITE);
#else
    pthread_mutex_lock(&pool->mutex);
#endif
    float progress = (float)pool->completed / pool->total * 100;
#ifdef _WIN32
    ReleaseMutex(pool->mutex);
#else
    pthread_mutex_unlock(&pool->mutex);
#endif
    return progress;
}
