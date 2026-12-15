#include "files_explorer.h"
#include <gtk/gtk.h>
#include <stdio.h>

int main(void) {
    char *file = getInputFile();
    if (file) {
        printf("Fichier : %s\n", file);
        g_free(file);
    } else {
        printf("Aucun fichier\n");
    }

    return 0;
}
