#include "gui/files_explorer.h"
#include <string.h>
#include <stdlib.h>
#include <gtk-3.0/gtk/gtk.h>

struct args_files_explorer *init_args_explorer(pthread_mutex_t *mutex) {
    struct args_files_explorer *args = malloc(sizeof(struct args_files_explorer));
    if (!args)
        return NULL;

    args->mutex = mutex;
    args->filename = NULL;

    return args;
}

void *display_explorer_and_get_filename(void *a) {
    if (!a)
        return NULL;

    struct args_files_explorer *args = (struct args_files_explorer *)a;

    if (args->mutex)
        if (pthread_mutex_trylock(args->mutex) != 0)
            return NULL;

    gtk_init(NULL, NULL);

    GtkWidget *dialog = gtk_file_chooser_dialog_new(
        "Files explorer",
        NULL,
        GTK_FILE_CHOOSER_ACTION_OPEN,
        "Close", GTK_RESPONSE_CANCEL,
        "Open", GTK_RESPONSE_ACCEPT,
        NULL
    );

    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT)
        args->filename = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog));

    gtk_widget_destroy(dialog);

    while (gtk_events_pending()) // while gtk treats the dialog
        gtk_main_iteration();

    if (args->mutex)
        pthread_mutex_unlock(args->mutex);

    return NULL;
}

/*
 * Return an allocated filename selected by the user, filename has te be freed by g_free
 */
char *getInputFile_with_thread(pthread_mutex_t *mutex) {
    char *filename = NULL;
    pthread_t thread_explorer;
    struct args_files_explorer *args = init_args_explorer(mutex);
    if (!args)
        return NULL;

    if (pthread_create(&thread_explorer, NULL, display_explorer_and_get_filename, args) == 0) {
        pthread_join(thread_explorer, NULL);
        filename = args->filename;
    }

    free(args);
    return filename;
}

char *getInputFile(void) {
    gtk_init(NULL, NULL);

    GtkWidget *dialog = gtk_file_chooser_dialog_new(
        "Files explorer",
        NULL,
        GTK_FILE_CHOOSER_ACTION_OPEN,
        "Close", GTK_RESPONSE_CANCEL,
        "Open", GTK_RESPONSE_ACCEPT,
        NULL
    );

    char *filename = NULL;
    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT)
        filename = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog));

    gtk_widget_destroy(dialog);

    while (gtk_events_pending())
        gtk_main_iteration();

    return filename;
}

char *get_output_file(const char *default_name) {
    gtk_init(NULL, NULL);

    GtkWidget *dialog = gtk_file_chooser_dialog_new(
        "Save as",
        NULL,
        GTK_FILE_CHOOSER_ACTION_SAVE,
        "Cancel", GTK_RESPONSE_CANCEL,
        "Save", GTK_RESPONSE_ACCEPT,
        NULL
    );
    GtkFileChooser *chooser = GTK_FILE_CHOOSER(dialog);
    gtk_file_chooser_set_do_overwrite_confirmation(chooser, TRUE);
    if (default_name)
        gtk_file_chooser_set_current_name(chooser, default_name);

    char *filename = NULL;
    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
        char *chosen = gtk_file_chooser_get_filename(chooser);
        if (chosen) {
            filename = strdup(chosen);
            g_free(chosen);
        }
    }

    gtk_widget_destroy(dialog);

    while (gtk_events_pending())
        gtk_main_iteration();

    return filename;
}
