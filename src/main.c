#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <sys/stat.h>
#include <dirent.h>
#include "../include/decoder.h"
#include "../include/renderer.h"

// everything the arguments can change
typedef struct {
    int num_threads;     // -t: threads that decode the pixels (default 4)
    char imageurl[1024]; // -u (or just the image), empty means use the default image
    char folder[1000];   // -s: a folder of frames 00001.pgm, 00002.pgm, ... to play like a gif (1000 so /00001.pgm still fits in imageurl)
    int fps;             // -f: frames per second for -s
    char sound[1024];    // -a: a wav file to play with the frames (for videos)
    int bench;           // -b: time 1 to 16 threads instead of opening a window
    int show_threads;    // -v: color each thread's part of the image differently
} Options;

// Params: None
// Return: None
// prints every option and what it does (for -h or --help)
static void print_help(void) {
    fprintf(stdout, "usage: ./pgmview [image.pgm] [-t threads] [-s folder] [-f fps] [-a sound.wav] [-b] [-v] [-c]\n");
    fprintf(stdout, "  -u  the image to show, same as just giving it (default ./assets/1080pmountains.pgm)\n");
    fprintf(stdout, "  -t  threads that decode the pixels, 1 to 64 (default 4)\n");
    fprintf(stdout, "  -s  a folder of frames 00001.pgm, 00002.pgm, ... to play like a gif\n");
    fprintf(stdout, "  -f  frames per second for -s, 1 to 60 (default 30)\n");
    fprintf(stdout, "  -a  a wav file to play with the frames (for videos)\n");
    fprintf(stdout, "  -b  times the decode with 1 to 16 threads, no window\n");
    fprintf(stdout, "  -v  colors each thread's part of the image differently, to see how it got split up\n");
    fprintf(stdout, "  -c  deletes the frames and sound.wav that make_frames.sh put in the frames folder\n");
    fprintf(stdout, "  -h  shows this\n");
    fprintf(stdout, "esc or q closes the window\n");
    fprintf(stdout, "to show a png, jpg or any other picture, make a pgm from it first: ./make_pgm.sh picture.png\n");
}

// Params: text - the number after -t or -f, as text
// Return: the number, or -1 if it isnt a whole number (so 2.5 or 4abc dont get through)
// turns the number after -t or -f into an int
static int read_number(char *text) {
    char *end = NULL;
    long value = strtol(text, &end, 10);
    if (end == text || *end != '\0' || value < 0 || value > 1000000) {
        return -1;
    }
    return (int) value;
}

// Params: None
// Return: 0 if everything got deleted (or there was nothing to delete), 1 if something couldnt be deleted
// -c: deletes what make_frames.sh made (the .pgm frames and sound.wav) so a long video doesnt keep taking up space.
// anything else in frames stays
static int clear_frames(void) {
    DIR *frames_dir = opendir("frames");
    if (frames_dir == NULL) {
        if (errno == ENOENT) {
            fprintf(stdout, "Nothing To Clear (theres no frames folder here)\n");
            return 0;
        }
        fprintf(stderr, "Could Not Open Folder frames (%s)\n", strerror(errno));
        return 1;
    }

    struct dirent *entry;
    char file[1100]; // frames/ plus the longest name a folder can have (1024 on mac)
    int deleted = 0;
    int failed = 0;

    while ((entry = readdir(frames_dir)) != NULL) {
        size_t length = strlen(entry->d_name);
        int is_frame = length > 4 && strcmp(entry->d_name + length - 4, ".pgm") == 0;
        if (!is_frame && strcmp(entry->d_name, "sound.wav") != 0) {
            continue; // also skips . and ..
        }

        snprintf(file, sizeof(file), "frames/%s", entry->d_name);
        if (remove(file) == 0) {
            deleted++;
        } else if (errno != ENOENT) { // already gone is fine, like the ._ files mac keeps next to each one on a usb drive
            fprintf(stderr, "Could Not Delete %s (%s)\n", file, strerror(errno));
            failed = 1;
        }
    }

    closedir(frames_dir);
    fprintf(stdout, "Deleted %d files from frames\n", deleted);
    return failed;
}

// Params: dest - where the path goes | size - how many bytes dest has | value - the path after the tag | tag - the tag, for the error
// Return: None
// copies the path after -u, -s or -a into dest. a path too long to fit prints an error and exits with 1
static void copy_path(char *dest, size_t size, char *value, char *tag) {
    if (strlen(value) >= size) {
        fprintf(stderr, "Invalid Argument For Tag %s (the path is too long)\n", tag);
        exit(1);
    }
    strcpy(dest, value);
}

// Params: value - the number after the tag, as text | min - smallest number allowed | max - biggest number allowed | tag - the tag, for the error
// Return: the number
// reads the number after -t or -f. if it isnt a whole number from min to max it prints an error and exits with 1
static int read_number_in_range(char *value, int min, int max, char *tag) {
    int number = read_number(value);
    if (number < min || number > max) {
        fprintf(stderr, "Invalid Argument For Tag %s\n", tag);
        exit(1);
    }
    return number;
}

// Params: argc - how many arguments there are | argv - the arguments | i - which one to read | opt - where its value goes |
// fps_given - gets set to 1 when it reads -f
// Return: 1 if it used the argument after it as its value (so the caller skips that one), 0 if not
// reads one argument (and its value) into opt. -c and -h do their thing and exit, a bad argument prints an error and exits with 1
static int read_one_argument(int argc, char **argv, int i, Options *opt, int *fps_given) {
    char *arg = argv[i];
    char *value = i + 1 < argc ? argv[i + 1] : NULL; // tags like -t need a value after them

    // strcmp gives 0 when they match
    if (strcmp(arg, "-u") == 0 && value != NULL) {
        copy_path(opt->imageurl, sizeof(opt->imageurl), value, "-u");
        return 1;
    } else if (strcmp(arg, "-t") == 0 && value != NULL) {
        opt->num_threads = read_number_in_range(value, 1, 64, "-t"); // capped so a typo like -t 10000 doesnt make 10000 threads
        return 1;
    } else if (strcmp(arg, "-s") == 0 && value != NULL) {
        copy_path(opt->folder, sizeof(opt->folder), value, "-s"); // folder is shorter than imageurl, which leaves room for /00001.pgm
        return 1;
    } else if (strcmp(arg, "-f") == 0 && value != NULL) {
        opt->fps = read_number_in_range(value, 1, 60, "-f");
        *fps_given = 1;
        return 1;
    } else if (strcmp(arg, "-a") == 0 && value != NULL) {
        copy_path(opt->sound, sizeof(opt->sound), value, "-a");
        return 1;
    } else if (strcmp(arg, "-c") == 0) {
        exit(clear_frames()); // like -h, it just does this and stops
    } else if (strcmp(arg, "-b") == 0) {
        opt->bench = 1;
    } else if (strcmp(arg, "-v") == 0) {
        opt->show_threads = 1;
    } else if (strcmp(arg, "-h") == 0 || strcmp(arg, "--help") == 0) {
        print_help();
        exit(0);
    } else if (arg[0] != '-' && opt->imageurl[0] == '\0' && strlen(arg) < sizeof(opt->imageurl)) {
        strcpy(opt->imageurl, arg); // the image can also be given on its own, like ./pgmview picture.pgm
    } else {
        fprintf(stderr, "Invalid Argument %s\n", arg); // unknown tag, or a tag with no value after it
        exit(1);
    }
    return 0;
}

// Params: opt - the options from the arguments | fps_given - 1 if -f was given
// Return: None
// catches options that dont make sense together. prints an error and exits with 1 if it finds one
static void check_combinations(Options *opt, int fps_given) {
    // -s plays a folder instead of one image, so giving both is a mistake (one of them would just get ignored)
    if (opt->folder[0] != '\0' && opt->imageurl[0] != '\0') {
        fprintf(stderr, "Invalid Argument: give an image or -s with a folder, not both\n");
        exit(1);
    }
    // -f is how fast -s plays, so without -s it wouldnt do anything
    if (opt->folder[0] == '\0' && fps_given == 1) {
        fprintf(stderr, "Invalid Argument For Tag -f (it only does something with -s)\n");
        exit(1);
    }
}

// Params: argc - how many arguments there are | argv - the arguments | opt - where the options go
// Return: None
// fills opt with the defaults, then reads the arguments into it. a bad one prints an error and exits with 1
static void read_arguments(int argc, char **argv, Options *opt) {
    opt->num_threads = 4;
    opt->imageurl[0] = '\0';
    opt->folder[0] = '\0';
    opt->fps = 30;
    opt->sound[0] = '\0';
    opt->bench = 0;
    opt->show_threads = 0;
    int fps_given = 0;

    for (int i = 1; i < argc; i++) {
        i += read_one_argument(argc, argv, i, opt, &fps_given); // skips the value if that argument used one
    }
    check_combinations(opt, fps_given);

    // with -s the first frame is the image we open, the rest get loaded while it plays
    if (opt->folder[0] != '\0') {
        snprintf(opt->imageurl, sizeof(opt->imageurl), "%s/%05d.pgm", opt->folder, 1);
    }
}

// Params: path - the image that couldnt be opened | opt - the options, to know if it came from -s
// Return: None
// says which file couldnt be opened and why, with how to fix the usual mistakes
static void explain_missing_image(char *path, Options *opt) {
    int error = errno; // saved, since stat below can change it
    struct stat info;
    if (opt->folder[0] != '\0' && stat(opt->folder, &info) != 0) {
        fprintf(stderr, "Could Not Open Folder %s (%s)\n", opt->folder, strerror(errno));
    } else if (opt->folder[0] != '\0' && !S_ISDIR(info.st_mode)) {
        fprintf(stderr, "Could Not Open Folder %s (its a file, -s is for a folder of frames. to show one image leave out -s)\n", opt->folder);
    } else if (opt->folder[0] != '\0') {
        fprintf(stderr, "Could Not Open %s (-s needs a folder of frames named 00001.pgm, 00002.pgm, ... like make_frames.sh makes)\n", path);
    } else if (opt->imageurl[0] == '\0') {
        fprintf(stderr, "Could Not Open Image %s (run pgmview from the image-decoder folder, or give it an image)\n", path);
    } else {
        fprintf(stderr, "Could Not Open Image %s (%s)\n", path, strerror(error));
    }
}

// Params: path - a file name that goes into a command we print
// Return: the quote to put on both sides of it: "" if it doesnt need one, a double quote, or a single quote
// the commands we print have to work when they're copied, so a name with spaces or other odd characters
// (like "my photo (1).jpg") gets quotes around it. names like assets/photo.pgm stay as they are.
// single quotes if it has $ ` " \ or ! in it, since the shell still reads those inside double quotes
static char *quote_for(char *path) {
    size_t safe = strspn(path, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-/+");
    if (path[safe] == '\0') {
        return "";
    }
    if (strpbrk(path, "$`\"\\!") != NULL) {
        return "'";
    }
    return "\"";
}

// Params: file - the file load_image said no to | path - its name, for the message
// Return: None
// load_image only says no, so this looks at the first bytes of the file to say what it actually is and how to
// fix it (most kinds of files always start the same way, like a png starts with \x89PNG and a mp4 has ftyp in it)
static void explain_bad_image(FILE *file, char *path) {
    unsigned char start[12] = { 0 };
    rewind(file);
    size_t got = fread(start, 1, sizeof(start), file);
    char *q = quote_for(path);

    char *picture = NULL; // what kind of picture it is, if its one
    if (memcmp(start, "\x89PNG", 4) == 0) {
        picture = "a PNG";
    } else if (memcmp(start, "\xFF\xD8\xFF", 3) == 0) {
        picture = "a JPEG";
    } else if (memcmp(start, "BM", 2) == 0) {
        picture = "a BMP";
    } else if (memcmp(start, "II*\0", 4) == 0 || memcmp(start, "MM\0*", 4) == 0) {
        picture = "a TIFF";
    } else if (memcmp(start, "RIFF", 4) == 0 && memcmp(start + 8, "WEBP", 4) == 0) {
        picture = "a WEBP";
    } else if (memcmp(start + 4, "ftyp", 4) == 0 && (memcmp(start + 8, "hei", 3) == 0 || memcmp(start + 8, "mif1", 4) == 0 || memcmp(start + 8, "avif", 4) == 0)) {
        picture = "a HEIC (like iphone photos)";
    } else if (start[0] == 'P' && (start[1] == '3' || start[1] == '6')) {
        picture = "a color PPM";
    } else if (start[0] == 'P' && (start[1] == '1' || start[1] == '4')) {
        picture = "a black and white PBM";
    }

    if (got == 0) {
        fprintf(stderr, "Invalid PGM Image: %s is empty\n", path);
    } else if (picture != NULL) {
        fprintf(stderr, "Invalid PGM Image: %s is %s, not a pgm. make a pgm from it with: ./make_pgm.sh %s%s%s\n", path, picture, q, path, q);
    } else if (memcmp(start, "GIF8", 4) == 0) {
        fprintf(stderr, "Invalid PGM Image: %s is a GIF, not a pgm. make a pgm from it with: ./make_pgm.sh %s%s%s (or frames to play it with: ./make_frames.sh %s%s%s)\n", path, q, path, q, q, path, q);
    } else if ((memcmp(start + 4, "ftyp", 4) == 0 && memcmp(start + 8, "M4A", 3) == 0)
               || (memcmp(start, "RIFF", 4) == 0 && memcmp(start + 8, "WAVE", 4) == 0) || memcmp(start, "ID3", 3) == 0) {
        fprintf(stderr, "Invalid PGM Image: %s is a sound, not a picture. sound goes after -a, with frames from -s (see ./pgmview -h)\n", path);
    } else if (memcmp(start + 4, "ftyp", 4) == 0 || memcmp(start, "\x1A\x45\xDF\xA3", 4) == 0
               || (memcmp(start, "RIFF", 4) == 0 && memcmp(start + 8, "AVI ", 4) == 0)) {
        fprintf(stderr, "Invalid PGM Image: %s is a video. make frames and sound from it with: ./make_frames.sh %s%s%s\n", path, q, path, q);
    } else if (start[0] == 'P' && (start[1] == '5' || start[1] == '2')) {
        fprintf(stderr, "Invalid PGM Image: the header of %s is broken (after P5 or P2 it needs the width, height and max gray, 1 to 65535) or the image is bigger than 16384 x 16384\n", path);
    } else {
        fprintf(stderr, "Invalid PGM Image: %s isnt a pgm (a pgm starts with P5 or P2)\n", path);
    }
}

// Params: path - the image to open | opt - the options, to explain what went wrong
// Return: the open file, or NULL if it couldnt be opened (after saying why)
// opens the image. a folder, or a file that isnt there, gets an error that says what to do instead
static FILE *open_image(char *path, Options *opt) {
    // on mac and linux a folder opens like a file (it just has nothing in it), so check for that first
    struct stat info;
    if (stat(path, &info) == 0 && S_ISDIR(info.st_mode)) {
        fprintf(stderr, "Could Not Open Image %s (its a folder, to play the frames in it use: ./pgmview -s %s%s%s)\n", path, quote_for(path), path, quote_for(path));
        return NULL;
    }

    // open file with read byte
    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        explain_missing_image(path, opt);
    }
    return file;
}

// Params: image - the header load_image read | file - the image file, right after the header | opt - the options
// Return: 0 if it worked, 1 if something failed
// with -b times the decode with 1 to 16 threads, otherwise decodes the image into a window and shows it
static int show_or_time(PGMImg *image, FILE *file, Options *opt) {
    if (opt->bench == 1) {
        int result = benchmark(image, file);
        if (result != 0) {
            fprintf(stderr, "Could Not Read Pixels (file is too short or out of memory)\n");
        }
        return result;
    }
    return render(image, file, opt->num_threads, opt->folder, opt->fps, opt->sound);
}

// Params: argc - how many arguments there are | argv - the arguments
// Return: 0 if it worked, 1 if something went wrong (the exit code)
// reads the arguments, opens and loads the image, then shows it (render) or times it (benchmark)
int main(int argc, char **argv) {
    Options opt;
    read_arguments(argc, argv, &opt);
    show_threads = opt.show_threads; // the decoder reads this

    char *path = opt.imageurl[0] != '\0' ? opt.imageurl : "./assets/1080pmountains.pgm";
    FILE *file = open_image(path, &opt);
    if (file == NULL) {
        return 1;
    }

    PGMImg *image = load_image(file);
    if (image == NULL) {
        explain_bad_image(file, path);
        fclose(file);
        return 1;
    }
    fprintf(stdout, "Size: %d x %d, max gray %d\n", image->width, image->height, image->maximum_g);

    int result = show_or_time(image, file, &opt);

    free(image);
    fclose(file);

    return result;
}
