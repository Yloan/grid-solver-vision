#ifndef FILES_EXPLORER_C
#define FILES_EXPLORER_C

#include <pthread.h>

struct args_files_explorer {
    pthread_mutex_t *mutex;
    char *filename;
};

struct args_files_explorer *init_args_explorer(pthread_mutex_t *mutex);
void *display_explorer_and_get_filename(void *a);
char *getInputFile_with_thread(pthread_mutex_t *mutex);
char *getInputFile(void);
char *get_output_file(const char *default_name);

#endif
