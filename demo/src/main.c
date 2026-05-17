// DIF codec demo application

#include "cli.h"
#include "dif.h"
#include "logger.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

// Get file extension from path
static const char* get_extension(const char* path){
    const char* dot = strrchr(path, '.');
    if (!dot || dot == path)
        return "";
    return dot + 1;
}

// Create new path with different extension
static char* change_extension(const char* path, const char* new_ext){
    const char* dot = strrchr(path, '.');
    size_t base_len = dot ? (size_t) (dot - path) : strlen(path);

    char* result = malloc(base_len + strlen(new_ext) + 2);
    if (!result)
        return NULL;

    memcpy(result, path, base_len);
    result[base_len] = '.';
    strcpy(result + base_len + 1, new_ext);

    return result;
}

// Extract basename from path (without directory and extension)
static char* get_basename(const char* path){
    const char* slash = strrchr(path, '/');
    const char* name = slash ? slash + 1 : path;
    const char* dot = strrchr(name, '.');
    size_t len = dot ? (size_t) (dot - name) : strlen(name);

    char* result = malloc(len + 1);
    if (result){
        memcpy(result, name, len);
        result[len] = '\0';
    }
    return result;
}

// Check if file is DIF format
static int is_dif_file(const char* path){
    const char* ext = get_extension(path);
    return (strcasecmp(ext, "dif") == 0);
}

// Check if file is native PNM format
static int is_pnm_file(const char* path){
    const char* ext = get_extension(path);
    return (strcasecmp(ext, "pgm") == 0 || strcasecmp(ext, "ppm") == 0 ||
            strcasecmp(ext, "pnm") == 0 || strcasecmp(ext, "pbm") == 0);
}

// Check if file format is supported (needs conversion)
static int is_supported_format(const char* path){
    const char* ext = get_extension(path);
    const char* formats[] = {"png", "jpg", "jpeg", "gif", "bmp", "tiff", "tif", "webp", NULL};

    for (int i = 0; formats[i]; i++){
        if (strcasecmp(ext, formats[i]) == 0)
            return 1;
    }
    return 0;
}

// Check if external command exists
static int command_exists(const char* cmd){
    char buf[256];
    snprintf(buf, sizeof(buf), "which %s > /dev/null 2>&1", cmd);
    return (system(buf) == 0);
}

// Get file size in bytes
static long get_file_size(const char* path){
    struct stat st;
    if (stat(path, &st) != 0)
        return -1;
    return st.st_size;
}

// Check if file exists
static int file_exists(const char* path){
    return (access(path, F_OK) == 0);
}

// Get current time in milliseconds
static double get_time_ms(void){
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1000000.0;
}

// Convert image to PNM format using external tools
static char* convert_to_pnm(const char* input, const Options* opts){
    char* basename = get_basename(input);
    if (!basename)
        return NULL;

    char* output = malloc(strlen(basename) + 32);
    if (!output){
        free(basename);
        return NULL;
    }
    snprintf(output, strlen(basename) + 32, "/tmp/%s_tmp.ppm", basename);
    free(basename);

    char cmd[1024];

    /* Try ImageMagick first */
    if (command_exists("convert")){
        snprintf(cmd, sizeof(cmd), "convert \"%s\" -depth 8 ppm:\"%s\" 2>/dev/null", input, output);

        if (opts->verbose >= 2)
            log_debug("Converting with ImageMagick: %s", input);

        if (system(cmd) == 0 && file_exists(output))
            return output;
    }

    /* Try NetPBM tools */
    const char* ext = get_extension(input);
    const char* converter = NULL;

    if (strcasecmp(ext, "jpg") == 0 || strcasecmp(ext, "jpeg") == 0)
        converter = "jpegtopnm";
    else if (strcasecmp(ext, "png") == 0)
        converter = "pngtopnm";
    else if (strcasecmp(ext, "gif") == 0)
        converter = "giftopnm";
    else if (strcasecmp(ext, "bmp") == 0)
        converter = "bmptopnm";
    else if (strcasecmp(ext, "tiff") == 0 || strcasecmp(ext, "tif") == 0)
        converter = "tifftopnm";

    if (converter && command_exists(converter)){
        snprintf(cmd, sizeof(cmd), "%s \"%s\" > \"%s\" 2>/dev/null", converter, input, output);

        if (opts->verbose >= 2)
            log_debug("Converting with %s: %s", converter, input);

        if (system(cmd) == 0 && file_exists(output)){
            long size = get_file_size(output);
            if (size > 0)
                return output;
        }
    }

    /* Try ffmpeg as last resort */
    if (command_exists("ffmpeg")){
        snprintf(cmd, sizeof(cmd), "ffmpeg -y -i \"%s\" \"%s\" 2>/dev/null", input, output);

        if (opts->verbose >= 2)
            log_debug("Converting with ffmpeg: %s", input);

        if (system(cmd) == 0 && file_exists(output))
            return output;
    }

    free(output);
    return NULL;
}

// Display compression statistics
static void show_stats(const char* input, const char* output, double time_ms, const Options* opts){
    long input_size = get_file_size(input);
    long output_size = get_file_size(output);

    if (input_size <= 0 || output_size <= 0)
        return;

    if (opts->stats){
        const DIFStats* stats = dif_get_stats();
        if (stats && stats->total_pixels > 0){
            dif_print_stats(stats, 1);
        }
        else{
            /* Fallback basic stats */
            float ratio = (float) output_size / (float) input_size * 100.0f;
            long saved = input_size - output_size;

            log_info("Compression statistics:");
            log_info("  Input:       %ld bytes", input_size);
            log_info("  Output:      %ld bytes", output_size);
            log_info("  Ratio:       %.1f%%", ratio);
            log_info("  Saved:       %ld bytes", saved);
        }
    }
    else if (opts->verbose >= 1){
        float ratio = (float) output_size / (float) input_size * 100.0f;
        log_info("Compression: %ld -> %ld bytes (%.1f%%)", input_size, output_size, ratio);
    }

    /* If timing enabled, show detailed timing from library */
    if (opts->timing){
        const DIFStats* stats = dif_get_stats();
        if (stats && stats->time_total_ms > 0){
            dif_print_timing(stats);
        }
        else{
            /* Fallback basic timing */
            log_info("Time: %.2f ms", time_ms);
        }
    }
}

// Encode PNM file to DIF format
static int encode_pnm_to_dif(const char* input, const char* output, const Options* opts){
    double start = 0;

    if (opts->verbose >= 1)
        log_info("Encoding: %s -> %s", input, output);

    /* Enable stats collection if -s or -t flags are set */
    if (opts->stats || opts->timing)
        dif_set_stats_enabled(1);
    else
        dif_set_stats_enabled(0);

    if (opts->timing)
        start = get_time_ms();

    int result = pnmtodif(input, output);

    double elapsed = 0;
    if (opts->timing)
        elapsed = get_time_ms() - start;

    if (result == DIF_OK)
        show_stats(input, output, elapsed, opts);
    else
        log_error("Encoding failed: %s", input);

    return result;
}

// Encode any image to DIF format
static int encode_image(const char* input, const char* output_opt, const Options* opts){
    char* output = NULL;
    char* pnm_file = NULL;
    int result;

    /* Determine output file */
    if (output_opt)
        output = strdup(output_opt);
    else
        output = change_extension(input, "dif");

    if (!output){
        log_error("Memory allocation failed");
        return CLI_ERR_MEMORY;
    }

    /* Check if output exists */
    if (file_exists(output) && !opts->force){
        log_error("File %s exists (use -f to overwrite)", output);
        free(output);
        return CLI_ERR_FILE;
    }

    /* Process based on input format */
    if (is_pnm_file(input)){
        result = encode_pnm_to_dif(input, output, opts);
    }
    else if (is_supported_format(input)){
        pnm_file = convert_to_pnm(input, opts);
        if (!pnm_file){
            log_error("Cannot convert: %s", input);
            log_error("Install ImageMagick or NetPBM tools");
            free(output);
            return CLI_ERR_CONVERT;
        }

        result = encode_pnm_to_dif(pnm_file, output, opts);

        unlink(pnm_file);
        free(pnm_file);
    }
    else{
        log_error("Unsupported format: %s", input);
        free(output);
        return CLI_ERR_FILE;
    }

    free(output);
    return result;
}

// Decode DIF file to PNM format
static int decode_dif(const char* input, const char* output_opt, const Options* opts){
    double start = 0, time_load = 0, time_save = 0;

    /* Enable stats collection if -s or -t flags are set */
    if (opts->stats || opts->timing)
        dif_set_stats_enabled(1);
    else
        dif_set_stats_enabled(0);

    if (opts->timing)
        start = get_time_ms();

    /* Load DIF image */
    Image* img = dif_load(input);
    if (!img){
        log_error("Cannot decode: %s", input);
        return CLI_ERR_FILE;
    }

    if (opts->timing)
        time_load = get_time_ms() - start;

    /* Determine output file */
    char* output = NULL;
    if (output_opt)
        output = strdup(output_opt);
    else{
        const char* ext = (img->layers == 1) ? "pgm" : "ppm";
        output = change_extension(input, ext);
    }

    if (!output){
        log_error("Memory allocation failed");
        dif_free_image(img);
        return CLI_ERR_MEMORY;
    }

    /* Check if output exists */
    if (file_exists(output) && !opts->force){
        log_error("File %s exists (use -f to overwrite)", output);
        dif_free_image(img);
        free(output);
        return CLI_ERR_FILE;
    }

    if (opts->verbose >= 1)
        log_info("Decoding: %s -> %s", input, output);

    if (opts->verbose >= 2)
        log_debug("Dimensions: %dx%d, %d layer(s)", img->width, img->height, img->layers);

    double save_start = get_time_ms();

    /* Save as PNM */
    int result = dif_save_pnm(img, output);

    if (opts->timing)
        time_save = get_time_ms() - save_start;

    /* Show decoding statistics */
    if (opts->stats){
        long input_size = get_file_size(input);
        long output_size = get_file_size(output);
        size_t num_pixels = (size_t) img->width * img->height;

        log_info("--- Decoding Statistics ---");
        log_info("  Image: %ux%u, %zu pixels (%s)", img->width, img->height, num_pixels,
                 img->layers == 1 ? "grayscale" : "RGB");
        if (input_size > 0 && output_size > 0)
        {
            float expansion = (float) output_size / (float) input_size;
            log_info("  Compressed: %ld B | Decompressed: %ld B | Expansion: %.2fx",
                     input_size, output_size, expansion);
        }
    }

    /* Show timing */
    if (opts->timing){
        double total = get_time_ms() - start;
        size_t num_pixels = (size_t) img->width * img->height;
        double mpps = (double) num_pixels / total / 1000.0;

        log_info("--- Timing ---");
        log_info("  Load+Decode: %.3f ms | Write: %.3f ms | Total: %.3f ms",
                 time_load, time_save, total);
        log_info("  Throughput: %.2f Mpx/s", mpps);
    }

    dif_free_image(img);

    if (result != DIF_OK){
        log_error("Write failed: %s", output);
        free(output);
        return CLI_ERR_FILE;
    }

    if (opts->verbose >= 1)
        log_info("Decoded: %s", output);

    /* Open viewer if requested */
    if (opts->viewer){
        char cmd[1024];
        snprintf(cmd, sizeof(cmd), "%s \"%s\" &", opts->viewer, output);

        if (opts->verbose >= 2)
            log_debug("Opening viewer: %s", opts->viewer);

        int ret = system(cmd);
        (void) ret;
    }

    free(output);
    return CLI_OK;
}

// Process a single file (encode or decode based on format)
static int process_file(const char* path, const Options* opts){
    if (!file_exists(path)){
        log_error("File not found: %s", path);
        return CLI_ERR_FILE;
    }

    if (opts->verbose >= 3)
        log_debug("Processing: %s", path);

    if (is_dif_file(path))
        return decode_dif(path, opts->output, opts);
    else
        return encode_image(path, opts->output, opts);
}

// Main entry point
int main(int argc, char* argv[]){
    Options opts;
    int retcode = CLI_OK;

    int ret = cli_parse_args(argc, argv, &opts);
    if (ret != CLI_OK){
        cli_show_help(argv[0]);
        return ret;
    }

    if (opts.version){
        cli_show_version();
        return CLI_OK;
    }

    if (opts.help){
        cli_show_help(argv[0]);
        return CLI_OK;
    }

    if (opts.file_count == 0){
        log_error("No input files specified");
        cli_show_help(argv[0]);
        return CLI_ERR_ARGS;
    }

    /* Set log level based on verbose level */
    /* If stats or timing is requested, ensure at least INFO level */
    int min_level = (opts.stats || opts.timing) ? 2 : opts.verbose;
    int effective_verbose = (opts.verbose > min_level) ? opts.verbose : min_level;

    switch (effective_verbose){
        case 0:
            log_set_level(LOG_ERROR);
            break;
        case 1:
            log_set_level(LOG_WARN);
            break;
        case 2:
            log_set_level(LOG_INFO);
            break;
        case 3:
        default:
            log_set_level(LOG_DEBUG);
            break;
    }

    /* Process each file */
    for (int i = 0; i < opts.file_count; i++){
        int result = process_file(opts.files[i], &opts);
        if (result != CLI_OK)
            retcode = result;
    }

    return retcode;
}