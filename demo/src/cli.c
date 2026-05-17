//Command line interface implementation

#include "cli.h"

#include "logger.h"

#include <getopt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define VERSION "1.0.0"

// Display version information
void cli_show_version(void) {
    printf("difcodec version %s\n", VERSION);
    printf("DIF Codec - Differential Image Encoder/Decoder\n");
    printf("Projet L3 Informatique - Programmation Avancee\n");
    printf("MOUFFOUK Yanis - MAJOULI Mohamed");
}

// Display help message
void cli_show_help(const char* prog_name) {
    printf("Usage: %s [OPTIONS] FILE...\n", prog_name);
    printf("\n");
    printf("DIF Codec - Differential Image Encoder/Decoder\n");
    printf("\n");
    printf("OPTIONS:\n");
    printf("  -h, --help           Show this help and exit\n");
    printf("  -V, --version        Show version and exit\n");
    printf("  -v, --verbose LEVEL  Verbosity level (0-3, default: 0)\n");
    printf("                         0 = errors only\n");
    printf("                         1 = info\n");
    printf("                         2 = debug\n");
    printf("                         3 = trace\n");
    printf("  -t, --timing         Show detailed timing breakdown\n");
    printf("                         - Per-phase timing (read/encode/write)\n");
    printf("                         - Throughput (Mpx/s, MB/s)\n");
    printf("  -s, --stats          Show detailed compression statistics\n");
    printf("                         - Size breakdown (header/payload)\n");
    printf("                         - Bits per pixel/value\n");
    printf("                         - VLC level distribution\n");
    printf("                         - Difference histogram\n");
    printf("                         - Entropy estimation\n");
    printf("  -f, --force          Overwrite existing files\n");
    printf("  -o, --output FILE    Output file (single input only)\n");
    printf("  -w, --viewer CMD     Viewer for decoded images\n");
    printf("\n");
    printf("FORMATS:\n");
    printf("  Native:    PGM, PPM, PNM, DIF\n");
    printf("  Converted: PNG, JPEG, GIF, BMP, TIFF, WEBP\n");
    printf("\n");
    printf("BEHAVIOR:\n");
    printf("  Standard image -> Encode to .dif\n");
    printf("  DIF file       -> Decode to .pgm/.ppm\n");
    printf("\n");
    printf("EXAMPLES:\n");
    printf("  %s image.png                 Encode to image.dif\n", prog_name);
    printf("  %s image.dif                 Decode to image.pgm/ppm\n", prog_name);
    printf("  %s -s image.ppm              Encode with detailed stats\n", prog_name);
    printf("  %s -t image.ppm              Encode with timing breakdown\n", prog_name);
    printf("  %s -s -t image.ppm           Full statistics + timing\n", prog_name);
    printf("  %s -w feh image.dif          Decode and view with feh\n", prog_name);
    printf("\n");
    printf("RETURN CODES:\n");
    printf("  0  Success\n");
    printf("  1  Invalid arguments\n");
    printf("  2  File error\n");
    printf("  3  Conversion error\n");
    printf("  4  Memory error\n");
}

// Initialize options with default values
void cli_init_options(Options* opts) {
    if (!opts)
        return;

    opts->help = false;
    opts->version = false;
    opts->verbose = 0;
    opts->timing = false;
    opts->force = false;
    opts->stats = false;
    opts->viewer = NULL;
    opts->output = NULL;
    opts->files = NULL;
    opts->file_count = 0;
}

// Parse command line arguments
int cli_parse_args(int argc, char* argv[], Options* opts) {
    static struct option long_options[] = {{"help", no_argument, NULL, 'h'},
                                           {"version", no_argument, NULL, 'V'},
                                           {"verbose", required_argument, NULL, 'v'},
                                           {"timing", no_argument, NULL, 't'},
                                           {"stats", no_argument, NULL, 's'},
                                           {"force", no_argument, NULL, 'f'},
                                           {"output", required_argument, NULL, 'o'},
                                           {"viewer", required_argument, NULL, 'w'},
                                           {NULL, 0, NULL, 0}};

    int opt;

    if (!opts)
        return CLI_ERR_ARGS;

    cli_init_options(opts);
    optind = 1;

    while ((opt = getopt_long(argc, argv, "hVv:tsfo:w:", long_options, NULL)) != -1){
        switch (opt){
            case 'h':
                opts->help = true;
                break;
            case 'V':
                opts->version = true;
                break;
            case 'v':{
                char* endptr;
                long level = strtol(optarg, &endptr, 10);
                if (*endptr != '\0' || level < 0 || level > 3){
                    log_error("Invalid verbose level: %s (must be 0-3)", optarg);
                    return CLI_ERR_ARGS;
                }
                opts->verbose = (int) level;
                break;
            }
            case 't':
                opts->timing = true;
                break;
            case 's':
                opts->stats = true;
                break;
            case 'f':
                opts->force = true;
                break;
            case 'o':
                opts->output = optarg;
                break;
            case 'w':
                opts->viewer = optarg;
                break;
            default:
                return CLI_ERR_ARGS;
        }
    }

    if (optind < argc){
        opts->files = &argv[optind];
        opts->file_count = argc - optind;
    }

    if (opts->output && opts->file_count > 1){
        log_error("Option -o incompatible with multiple files");
        return CLI_ERR_ARGS;
    }

    return CLI_OK;
}