#include "SDL_surface.h"
#include "images.h"
#include "binary.h"

#include <SDL2/SDL.h>
#include <err.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <sys/stat.h>
#include <time.h>

#define OUT_DIR "out"

// #define ROTATION 4 /* lvl 2.2 */
// #define ROTATION -25 /* lvl 2.1 */

typedef struct {
    struct timespec start;
} Timer;

void timer_start(Timer *timer) {
    clock_gettime(CLOCK_MONOTONIC, &timer->start);
}

double timer_dt(const Timer *timer) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);

    return (double)(now.tv_sec - timer->start.tv_sec)
         + (double)(now.tv_nsec - timer->start.tv_nsec) / 1e9;
}

typedef struct Paths {
    char base_dir[128];
    char grayscale[160];
    char contrasted[160];
    char rotation[160];
    char dilatation[160];
    char letters_dir[160];
    char words_letters_dir[160];
    char median_filter[160];
    char grid_coloured[160];
    char grid_gray[160];
    
} Paths ;

int main(int argc, const char *argv[])
{
    if (argc < 2)
        errx(1, "Error: no image precised.");

    const char *path = argv[1];
    int angle = 0;
    int automatic_rotation =0;
    Solver_Status status;
    if (argc == 3) {
        if(strcmp(argv[2],"auto")==0)
        {
            automatic_rotation = 1;
        }
        else
        {
            char * endptr = NULL;
            errno = 0;
            long parsed_angle = strtol(argv[2],&endptr,10);
            if(errno!= 0|| endptr == argv[2] || *endptr !='\0' || parsed_angle <-360 || parsed_angle>360)
            {
                errx(1,"Usage : %s image[angle|auto]",argv[0]);
            }
            angle =  (int)parsed_angle;
            /*angle = (int)strtol(argv[2], &endptr, 10);
            if (*endptr != '\0') {
                errx(1, "usage: %s image [angle]", argv[0]);  
            }*/
        }
    } else if (argc > 3) {
        errx(1, "usage: %s image [angle]", argv[0]);  
    }
    struct Paths out_paths = {0};
    // Take only the filename
    const char *base = strrchr(path, '/');
    base = base ? base + 1 : path;

    // Go to the point fro take the extention
    const char *dot = strrchr(base, '.');
    if (!dot || dot == base) errx(1, "Error: no extension in '%s'.", path);

    const char *extention = dot + 1;
    int is_png_or_jpg = strcmp(extention, "png") == 0
        || strcmp(extention, "jpg") == 0;
    if (!is_png_or_jpg) {
    	errx(1, "Error: the extention %s is not taken into account.\n", extention);
    }
    size_t stem_len = (size_t)(dot - base);

    snprintf(out_paths.base_dir, sizeof(out_paths.base_dir), "%s/%.*s", OUT_DIR, (int)stem_len, base);
    sprintf(out_paths.grayscale, "%s/grayscale.%s",
        out_paths.base_dir, extention);
    sprintf(out_paths.contrasted, "%s/contrasted.%s",
        out_paths.base_dir, extention);
    sprintf(out_paths.rotation, "%s/rotation.%s",
        out_paths.base_dir, extention);
    sprintf(out_paths.dilatation, "%s/dilation.%s",
        out_paths.base_dir, extention);
    sprintf(out_paths.median_filter, "%s/median_filter.%s",
        out_paths.base_dir, extention);
    sprintf(out_paths.grid_coloured, "%s/grid_coloured.%s",
        out_paths.base_dir, extention);
    sprintf(out_paths.grid_gray, "%s/grid_gray.%s",
        out_paths.base_dir, extention);
    sprintf(out_paths.letters_dir, "%s/letters", out_paths.base_dir);
    sprintf(out_paths.words_letters_dir, "%s/words", out_paths.base_dir);

    if (mkdir(OUT_DIR, 0755) != 0 && errno != EEXIST)
        err(1, "mkdir %s", OUT_DIR);
    if (mkdir(out_paths.base_dir, 0755) != 0 && errno != EEXIST)
        err(1, "mkdir %s", out_paths.base_dir);
    if (mkdir(out_paths.letters_dir, 0755) != 0 && errno != EEXIST)
        err(1, "mkdir %s", out_paths.letters_dir);
    if (mkdir(out_paths.words_letters_dir, 0755) != 0 && errno != EEXIST)
        err(1, "mkdir %s", out_paths.words_letters_dir);

    SDL_Surface *image = load_image(path);
    printf("image loaded.\n");

    SDL_Surface *conv = SDL_ConvertSurfaceFormat(image, SDL_PIXELFORMAT_RGBA32, 0);
    SDL_FreeSurface(image);
    if (!conv) errx(1, "%s", SDL_GetError());
    image = conv;
    SDL_Surface * coloured = SDL_DuplicateSurface(conv);
    if (!coloured) errx(1, "%s", SDL_GetError());
    Timer timer;

    //timer_start(&timer);
    //printf("rotated coloured in %.3f ms\n", timer_dt(&timer) * 1000.0);

    

    timer_start(&timer);
    grayscale(image);
    printf("grayscaled in %.3f ms\n", timer_dt(&timer) * 1000.0);
    save_image(image, out_paths.grayscale, extention);
    printf("saved to %s\n", out_paths.grayscale);

    timer_start(&timer);
    status = contrast(image);
    if(status != STATUS_OK)
    {
        errx(1,"could not apply contrast : %d",(int)status);
    }

    if(automatic_rotation)
    {
        SDL_Surface *binary_test = SDL_ConvertSurface(image,image->format,0);
        if(!binary_test)
        {
            errx(1,"Could not create rotation image %s",SDL_GetError());
        }
    

        status = binarize(binary_test,128);
        if(status != STATUS_OK)
        {
            SDL_FreeSurface(binary_test);
            errx(1, "Failed binarization angle detection");
        }
        int detected_angle = 0;

        status = detect_skew_angle(binary_test,15,&detected_angle);
        SDL_FreeSurface(binary_test);
        if(status != STATUS_OK)
        {
            errx(1,"Failed automatic detection : %d",status);
        }
        angle  = detected_angle;
        printf("Automatic detection angle : %d deg",angle);
    }

    printf("contrasted in %.3f ms\n", timer_dt(&timer) * 1000.0);
    save_image(image, out_paths.contrasted, extention);
    printf("saved to %s\n", out_paths.contrasted);

    timer_start(&timer);
    status = rotate_surface(&image, angle);
    if(status != STATUS_OK)
    {
        errx(1,"could not rotate the grayscale image");
    }

    status = rotate_surface(&coloured, angle);
    if(status != STATUS_OK)
    {
        errx(1,"could not rotate the colored image");
    }


    printf("rotated in %.3f ms\n", timer_dt(&timer) * 1000.0);
    save_image(image, out_paths.rotation, extention);
    printf("saved to %s\n", out_paths.rotation);
    

    Box grid = { 0 };
    timer_start(&timer);
    status = export_letters(image, out_paths.letters_dir, &grid);
    if (status == STATUS_GRID_NOT_FOUND) {
        printf("switching to gridless detection\n");
        status = export_gridless_letters(image, out_paths.letters_dir, &grid);
    }
    if (status != STATUS_OK) {
        SDL_FreeSurface(image);
        errx(1, "letter export failed: status %d", (int)status);
    }
    printf("letters exported in %.3f ms\n", timer_dt(&timer) * 1000.0);

    SDL_Surface *coloured_grid = extract_cell(coloured, grid.x, grid.y, grid.w, grid.h);
    if (coloured_grid == NULL)
        return STATUS_OOM;
    save_image(coloured_grid, out_paths.grid_coloured, extention);
    SDL_Surface *grid_gray = extract_cell(image, grid.x, grid.y, grid.w, grid.h);
    if (grid_gray == NULL)
        return STATUS_OOM;
    save_image(grid_gray, out_paths.grid_gray, extention);

    SDL_Surface *grayscaled_without_noise = SDL_ConvertSurface(image, image->format, 0);
    timer_start(&timer);
    median_filter(image, 1, 1);
    printf("median filter in %.3f ms\n", timer_dt(&timer) * 1000.0);
    save_image(image, out_paths.median_filter, extention);
    printf("saved to %s\n", out_paths.median_filter);

    
    SDL_Surface *gray = SDL_ConvertSurface(image, image->format, 0);
    SDL_Surface *dilated = SDL_ConvertSurface(image, image->format, 0);

    remove_grid(grid, dilated);


    /* dilatation */
    int rx = image->w / 75;
    if (rx < 1) rx = 1;
    timer_start(&timer);
    dilatation(dilated, rx, 1);
    printf("dilated in %.3f ms\n", timer_dt(&timer) * 1000.0);
    save_image(dilated, out_paths.dilatation, extention);
    printf("saved to %s\n", out_paths.dilatation);

    struct Boxes *words = locate_wordsToSearch(dilated, gray);
    parse_words(grayscaled_without_noise, grayscaled_without_noise, words, out_paths.words_letters_dir);
    
    for (size_t i = 0; i < words->size; i++) {
        printf("word %zu: x=%d y=%d w=%d h=%d\n", i,
               words->boxes[i].x, words->boxes[i].y,
               words->boxes[i].w, words->boxes[i].h);
    }
    SDL_Window *window = SDL_CreateWindow("words list", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 800, 600, SDL_WINDOW_RESIZABLE);
    SDL_Renderer *renderer = SDL_CreateRenderer(window, -1, 0);

    int running = 1;
    int scroll_y = 0;
    int speed_scroll = 5;
    SDL_Event event;
    while (running) {
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) running = 0;
            if (event.type == SDL_KEYDOWN) {
                if (event.key.keysym.sym == SDLK_ESCAPE) running = 0;
            }
            if (event.type == SDL_MOUSEWHEEL) {
                scroll_y += (event.wheel.preciseY *speed_scroll) * -1;
            }
        }
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);

        display_words_list(grayscaled_without_noise, renderer, words, scroll_y);
        SDL_RenderPresent(renderer);
        SDL_Delay(1000 / 24);
    }
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_FreeSurface(image);
    SDL_FreeSurface(dilated);
    SDL_FreeSurface(coloured);
    free(words->boxes);
    free(words);

    return 0;
}
