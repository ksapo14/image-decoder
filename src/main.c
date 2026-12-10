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

void print_help(void) {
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

// turns the number after -t or -f into an int. -1 if it isnt a whole number, so 2.5 or 4abc dont get through
int read_number(char *text) {
    char *end = NULL;
    long value = strtol(text, &end, 10);
    if (end == text || *end != '\0' || value < 0 || value > 1000000) {
        return -1;
    }
    return (int) value;
}

// -c: deletes what make_frames.sh made (the .pgm frames and sound.wav) so a long video doesnt keep taking up space.
// anything else in frames stays. returns 1 if something couldnt be deleted
int clear_frames(void) {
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

// reads the arguments into opt. a bad one prints an error and exits with 1
void read_arguments(int argc, char **argv, Options *opt) {
    opt->num_threads = 4;
    opt->imageurl[0] = '\0';
    opt->folder[0] = '\0';
    opt->fps = 30;
    opt->sound[0] = '\0';
    opt->bench = 0;
    opt->show_threads = 0;
    int fps_given = 0;

    for (int i = 1; i < argc; i++) {
        // strcmp gives 0 when they match, and i + 1 < argc makes sure the tag has a value after it
        if (strcmp(argv[i],"-u") == 0 && i + 1 < argc) {
            if (strlen(argv[i+1]) < sizeof(opt->imageurl)) {
                strcpy(opt->imageurl, argv[i+1]);
            } else {
                fprintf(stderr, "Invalid Argument For Tag -u (the path is too long)\n");
                exit(1);
            }
            i++; // skip the value we just used
        } else if (strcmp(argv[i],"-t") == 0 && i + 1 < argc) {
            opt->num_threads = read_number(argv[i+1]);
            if (opt->num_threads < 1 || opt->num_threads > 64) { // cap it so a typo like -t 10000 doesnt make 10000 threads
                fprintf(stderr, "Invalid Argument For Tag -t\n");
                exit(1);
            }
            i++;
        } else if (strcmp(argv[i],"-s") == 0 && i + 1 < argc) {
            if (strlen(argv[i+1]) < sizeof(opt->folder)) { // leaves room for /00001.pgm on the end
                strcpy(opt->folder, argv[i+1]);
            } else {
                fprintf(stderr, "Invalid Argument For Tag -s (the path is too long)\n");
                exit(1);
            }
            i++;
        } else if (strcmp(argv[i],"-f") == 0 && i + 1 < argc) {
            opt->fps = read_number(argv[i+1]);
            if (opt->fps < 1 || opt->fps > 60) {
                fprintf(stderr, "Invalid Argument For Tag -f\n");
                exit(1);
            }
            fps_given = 1;
            i++;
        } else if (strcmp(argv[i],"-a") == 0 && i + 1 < argc) {
            if (strlen(argv[i+1]) < sizeof(opt->sound)) {
                strcpy(opt->sound, argv[i+1]);
            } else {
                fprintf(stderr, "Invalid Argument For Tag -a (the path is too long)\n");
                exit(1);
            }
            i++;
        } else if (strcmp(argv[i],"-c") == 0) {
            exit(clear_frames()); // like -h, it just does this and stops
        } else if (strcmp(argv[i],"-b") == 0) {
            opt->bench = 1;
        } else if (strcmp(argv[i],"-v") == 0) {
            opt->show_threads = 1;
        } else if (strcmp(argv[i],"-h") == 0 || strcmp(argv[i],"--help") == 0) {
            print_help();
            exit(0);
        } else if (argv[i][0] != '-' && opt->imageurl[0] == '\0' && strlen(argv[i]) < sizeof(opt->imageurl)) {
            strcpy(opt->imageurl, argv[i]); // the image can also be given on its own, like ./pgmview picture.pgm
        } else {
            fprintf(stderr, "Invalid Argument %s\n", argv[i]); // unknown tag, or a tag with no value after it
            exit(1);
        }
    }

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

    // with -s the first frame is the image we open, the rest get loaded while it plays
    if (opt->folder[0] != '\0') {
        snprintf(opt->imageurl, sizeof(opt->imageurl), "%s/%05d.pgm", opt->folder, 1);
    }
}

// says which file couldnt be opened and why, with how to fix the usual mistakes
void explain_missing_image(char *path, Options *opt) {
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

// the commands we print have to work when they're copied, so a name with spaces or other odd characters
// (like "my photo (1).jpg") gets quotes around it. names like assets/photo.pgm stay as they are.
// single quotes if it has $ ` " \ or ! in it, since the shell still reads those inside double quotes
char *quote_for(char *path) {
    size_t safe = strspn(path, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-/+");
    if (path[safe] == '\0') {
        return "";
    }
    if (strpbrk(path, "$`\"\\!") != NULL) {
        return "'";
    }
    return "\"";
}

// load_image only says no, so this looks at the first bytes of the file to say what it actually is and how to
// fix it (most kinds of files always start the same way, like a png starts with \x89PNG and a mp4 has ftyp in it)
void explain_bad_image(FILE *file, char *path) {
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

// reads the arguments, loads the image, then shows it (render) or times it (benchmark)
int main(int argc, char **argv) {
    Options opt;
    read_arguments(argc, argv, &opt);
    show_threads = opt.show_threads; // the decoder reads this

    char *path = opt.imageurl[0] != '\0' ? opt.imageurl : "./assets/1080pmountains.pgm";

    // on mac and linux a folder opens like a file (it just has nothing in it), so check for that first
    struct stat info;
    if (stat(path, &info) == 0 && S_ISDIR(info.st_mode)) {
        fprintf(stderr, "Could Not Open Image %s (its a folder, to play the frames in it use: ./pgmview -s %s%s%s)\n", path, quote_for(path), path, quote_for(path));
        return 1;
    }

    // open file with read byte
    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        explain_missing_image(path, &opt);
        return 1;
    }

    PGMImg *image = load_image(file);
    if (image == NULL) {
        explain_bad_image(file, path);
        fclose(file);
        return 1;
    }
    fprintf(stdout, "Size: %d x %d, max gray %d\n", image->width, image->height, image->maximum_g);

    int result = 0;
    if (opt.bench == 1) {
        result = benchmark(image, file);
        if (result != 0) {
            fprintf(stderr, "Could Not Read Pixels (file is too short or out of memory)\n");
        }
    } else {
        result = render(image, file, opt.num_threads, opt.folder, opt.fps, opt.sound); // decodes into the window's texture and shows it, 1 if something failed
    }

    free(image);
    fclose(file);

    return result;
}
