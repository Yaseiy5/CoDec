// DIF codec implementation

#define _POSIX_C_SOURCE 199309L

#include "dif.h"

#include "logger.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static float g_compression_ratio = 0.0f;
static DIFStats g_stats = {0};
static int g_stats_enabled = 0;

// Get current time in milliseconds (monotonic)
static double get_time_ms(void){
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1000000.0;
}

// Reset statistics structure
static void reset_stats(void){
    memset(&g_stats, 0, sizeof(g_stats));
}

// Calculate entropy from histogram
static float calculate_entropy(const size_t* histogram, size_t total){
    if (total == 0)
        return 0.0f;

    float entropy = 0.0f;
    for (int i = 0; i < DIF_HISTOGRAM_BINS; i++){
        if (histogram[i] > 0){
            float p = (float) histogram[i] / (float) total;
            entropy -= p * log2f(p);
        }
    }
    return entropy;
}

// Create a new image
Image* dif_create_image(uint16_t width, uint16_t height, uint8_t layers){
    if (layers != 1 && layers != 3){
        log_error("Invalid layer count: %d (must be 1 or 3)", layers);
        return NULL;
    }

    Image* img = malloc(sizeof(Image));
    if (!img){
        log_error("Failed to allocate Image struct");
        return NULL;
    }

    size_t data_size = (size_t) width * height * layers;
    img->data = calloc(data_size, 1);
    if (!img->data){
        log_error("Failed to allocate image data (%zu bytes)", data_size);
        free(img);
        return NULL;
    }

    img->width = width;
    img->height = height;
    img->layers = layers;

    log_debug("Created image %dx%d, %d layer(s)", width, height, layers);
    return img;
}

// Free an image
void dif_free_image(Image* img){
    if (!img)
        return;
    free(img->data);
    free(img);
}

// Create a new byte buffer
Buffer* dif_create_buffer(size_t capacity){
    Buffer* buf = malloc(sizeof(Buffer));
    if (!buf){
        log_error("Failed to allocate Buffer struct");
        return NULL;
    }

    buf->data = malloc(capacity);
    if (!buf->data){
        log_error("Failed to allocate buffer data (%zu bytes)", capacity);
        free(buf);
        return NULL;
    }

    buf->size = 0;
    buf->capacity = capacity;

    log_debug("Created buffer with capacity %zu bytes", capacity);
    return buf;
}

// Free a buffer
void dif_free_buffer(Buffer* buf){
    if (!buf)
        return;
    free(buf->data);
    free(buf);
}

// Get default quantizer configuration
Quantizer dif_default_quantizer(void){
    Quantizer q = {.num_levels = 4,
                   .bits = {1, 2, 4, 8},
                   .offsets = {0, 2, 6, 22},
                   .bounds = {0, 2, 6, 22, 256}};

    log_debug("Quantizer: 4 levels [0,2) [2,6) [6,22) [22,256)");
    return q;
}

// Reconstruct quantizer from bits array
static Quantizer quantizer_from_bits(uint8_t num_levels, const uint8_t* bits){
    Quantizer q;
    q.num_levels = num_levels;

    uint16_t offset = 0;
    for (int i = 0; i < num_levels; i++){
        q.bits[i] = bits[i];
        q.bounds[i] = offset;
        q.offsets[i] = (uint8_t) offset;
        offset += (1 << bits[i]);
    }
    q.bounds[num_levels] = 256;

    log_debug("Reconstructed quantizer: %d levels", num_levels);
    return q;
}

// Create a bit writer
static BitWriter* bitwriter_create(Buffer* buf){
    BitWriter* bw = malloc(sizeof(BitWriter));
    if (!bw)
        return NULL;

    bw->buffer = buf;
    bw->current_byte = 0;
    bw->bit_pos = 7;

    return bw;
}

// Push bits to the buffer (MSB first)
static void bitwriter_push(BitWriter* bw, uint32_t value, int num_bits){
    for (int i = num_bits - 1; i >= 0; i--){
        uint8_t bit = (value >> i) & 1;
        bw->current_byte |= (bit << bw->bit_pos);

        if (bw->bit_pos == 0){
            if (bw->buffer->size < bw->buffer->capacity)
                bw->buffer->data[bw->buffer->size++] = bw->current_byte;
            bw->current_byte = 0;
            bw->bit_pos = 7;
        }
        else{
            bw->bit_pos--;
        }
    }
}

// Flush remaining bits to buffer
static void bitwriter_flush(BitWriter* bw){
    if (bw->bit_pos != 7 && bw->buffer->size < bw->buffer->capacity)
        bw->buffer->data[bw->buffer->size++] = bw->current_byte;

    log_debug("BitWriter flushed, total: %zu bytes", bw->buffer->size);
}

// Free a bit writer
static void bitwriter_free(BitWriter* bw){
    free(bw);
}

// Create a bit reader
static BitReader* bitreader_create(const uint8_t* data, size_t size){
    BitReader* br = malloc(sizeof(BitReader));
    if (!br)
        return NULL;

    br->data = data;
    br->size = size;
    br->byte_pos = 0;
    br->bit_pos = 7;

    return br;
}

// Pull a single bit from the reader
static uint8_t bitreader_pull_bit(BitReader* br){
    if (br->byte_pos >= br->size)
        return 0;

    uint8_t bit = (br->data[br->byte_pos] >> br->bit_pos) & 1;

    if (br->bit_pos == 0){
        br->bit_pos = 7;
        br->byte_pos++;
    }
    else{
        br->bit_pos--;
    }

    return bit;
}

// Pull multiple bits from the reader (MSB first)
static uint32_t bitreader_pull(BitReader* br, int num_bits){
    uint32_t value = 0;
    for (int i = 0; i < num_bits; i++)
        value = (value << 1) | bitreader_pull_bit(br);
    return value;
}

// Free a bit reader
static void bitreader_free(BitReader* br){
    free(br);
}

// Fold signed value to unsigned
static uint8_t fold_value(int16_t x){
    return (x < 0) ? (uint8_t) (-2 * x - 1) : (uint8_t) (2 * x);
}

// Unfold unsigned value to signed
static int16_t unfold_value(uint8_t y){
    return (y & 1) ? -((int16_t) (y + 1) / 2) : (int16_t) (y / 2);
}

// Find quantizer level for a value
static int find_level(uint8_t value, const Quantizer* q){
    for (int i = 0; i < q->num_levels - 1; i++){
        if (value < q->bounds[i + 1])
            return i;
    }
    return q->num_levels - 1;
}

// Encode a value using VLC
static void vlc_encode_value(BitWriter* bw, uint8_t value, const Quantizer* q){
    int level = find_level(value, q);

    switch (level){
        case 0:
            bitwriter_push(bw, 0x0, 1);
            break;
        case 1:
            bitwriter_push(bw, 0x2, 2);
            break;
        case 2:
            bitwriter_push(bw, 0x6, 3);
            break;
        default:
            bitwriter_push(bw, 0x7, 3);
            break;
    }

    uint8_t translated = value - q->offsets[level];
    bitwriter_push(bw, translated, q->bits[level]);
}

// Decode a VLC value
static uint8_t vlc_decode_value(BitReader* br, const Quantizer* q){
    int level = 0;

    while (level < q->num_levels - 1){
        if (bitreader_pull_bit(br) == 0)
            break;
        level++;
    }

    uint32_t val = bitreader_pull(br, q->bits[level]);
    return (uint8_t) (val + q->offsets[level]);
}

// Skip whitespace and comments in PNM file
static void skip_whitespace_and_comments(FILE* f){
    int c;
    while ((c = fgetc(f)) != EOF){
        if (c == '#'){
            while ((c = fgetc(f)) != EOF && c != '\n')
                ;
        }
        else if (!isspace(c)){
            ungetc(c, f);
            break;
        }
    }
}

// Load a PNM image (PGM P5 or PPM P6)
Image* dif_load_pnm(const char* filepath){
    log_info("Loading PNM: %s", filepath);

    FILE* f = fopen(filepath, "rb");
    if (!f){
        log_error("Cannot open file: %s", filepath);
        return NULL;
    }

    char magic[3] = {0};
    if (fread(magic, 1, 2, f) != 2){
        log_error("Failed to read magic number");
        fclose(f);
        return NULL;
    }

    uint8_t layers;
    if (strcmp(magic, "P5") == 0)
        layers = 1;
    else if (strcmp(magic, "P6") == 0)
        layers = 3;
    else{
        log_error("Invalid PNM magic: %s (expected P5 or P6)", magic);
        fclose(f);
        return NULL;
    }

    skip_whitespace_and_comments(f);

    int width, height, maxval;
    if (fscanf(f, "%d", &width) != 1){
        log_error("Failed to read width");
        fclose(f);
        return NULL;
    }

    skip_whitespace_and_comments(f);

    if (fscanf(f, "%d", &height) != 1){
        log_error("Failed to read height");
        fclose(f);
        return NULL;
    }

    skip_whitespace_and_comments(f);

    if (fscanf(f, "%d", &maxval) != 1){
        log_error("Failed to read maxval");
        fclose(f);
        return NULL;
    }

    fgetc(f);

    if (maxval != 255){
        log_error("Unsupported maxval: %d (only 255 supported)", maxval);
        fclose(f);
        return NULL;
    }

    log_debug("PNM: %dx%d, maxval=%d", width, height, maxval);

    Image* img = dif_create_image((uint16_t) width, (uint16_t) height, layers);
    if (!img){
        fclose(f);
        return NULL;
    }

    size_t data_size = (size_t) width * height * layers;
    size_t read = fread(img->data, 1, data_size, f);
    if (read != data_size){
        log_error("Failed to read pixel data (got %zu, expected %zu)", read, data_size);
        dif_free_image(img);
        fclose(f);
        return NULL;
    }

    fclose(f);
    log_info("Loaded PNM: %dx%d, %d layer(s)", width, height, layers);
    return img;
}

// Save an image as PNM (PGM P5 or PPM P6)
int dif_save_pnm(const Image* img, const char* filepath){
    log_info("Saving PNM: %s", filepath);

    if (!img || !img->data){
        log_error("Invalid image");
        return DIF_ERR_ARG;
    }

    FILE* f = fopen(filepath, "wb");
    if (!f){
        log_error("Cannot create file: %s", filepath);
        return DIF_ERR_FILE;
    }

    const char* magic = (img->layers == 1) ? "P5" : "P6";
    fprintf(f, "%s\n%d %d\n255\n", magic, img->width, img->height);

    size_t data_size = (size_t) img->width * img->height * img->layers;
    size_t written = fwrite(img->data, 1, data_size, f);
    if (written != data_size){
        log_error("Failed to write pixel data");
        fclose(f);
        return DIF_ERR_FILE;
    }

    fclose(f);
    log_info("Saved PNM: %dx%d, %d layer(s)", img->width, img->height, img->layers);
    return DIF_OK;
}

// Save an image as DIF
int dif_save(const Image* img, const char* filepath){
    log_info("Encoding DIF: %s", filepath);

    double time_start = 0, time_encode_start = 0, time_write_start = 0;
    if (g_stats_enabled){
        reset_stats();
        time_start = get_time_ms();
    }

    if (!img || !img->data){
        log_error("Invalid image");
        return DIF_ERR_ARG;
    }

    FILE* f = fopen(filepath, "wb");
    if (!f){
        log_error("Cannot create file: %s", filepath);
        return DIF_ERR_FILE;
    }

    Quantizer q = dif_default_quantizer();
    size_t num_pixels = (size_t) img->width * img->height;
    size_t total_values = num_pixels * img->layers;

    log_debug("Image: %dx%d, %d layer(s), %zu pixels", img->width, img->height, img->layers,
              num_pixels);

    /* Stats: image info */
    if (g_stats_enabled){
        g_stats.width = img->width;
        g_stats.height = img->height;
        g_stats.layers = img->layers;
        g_stats.total_pixels = num_pixels;
        g_stats.total_values = total_values;
        g_stats.original_size = total_values;
        g_stats.num_levels = q.num_levels;
        g_stats.min_diff = 127;
        g_stats.max_diff = -128;
        time_encode_start = get_time_ms();
        g_stats.time_read_ms = time_encode_start - time_start;
    }

    uint16_t magic = (img->layers == 1) ? DIF_MAGIC_GRAY : DIF_MAGIC_RGB;
    fwrite(&magic, 2, 1, f);
    fwrite(&img->width, 2, 1, f);
    fwrite(&img->height, 2, 1, f);
    fwrite(&q.num_levels, 1, 1, f);
    fwrite(q.bits, 1, q.num_levels, f);

    log_debug("Header: magic=0x%04X, size=%dx%d, quantizer=%d levels", magic, img->width,
              img->height, q.num_levels);

    uint8_t first_reduced[3];
    for (int layer = 0; layer < img->layers; layer++){
        first_reduced[layer] = img->data[layer] / 2;
        fwrite(&first_reduced[layer], 1, 1, f);
        log_debug("First pixel layer %d: %d -> %d (reduced)", layer, img->data[layer],
                  first_reduced[layer]);
    }

    size_t diff_count = total_values - img->layers;
    size_t buffer_capacity = (size_t) (diff_count * 1.375) + 16;

    Buffer* buf = dif_create_buffer(buffer_capacity);
    if (!buf){
        log_error("Failed to allocate compression buffer");
        fclose(f);
        return DIF_ERR_MEM;
    }

    BitWriter* bw = bitwriter_create(buf);
    if (!bw){
        log_error("Failed to create bit writer");
        dif_free_buffer(buf);
        fclose(f);
        return DIF_ERR_MEM;
    }

    uint8_t prev[3];
    for (int c = 0; c < img->layers; c++)
        prev[c] = first_reduced[c];

    /* Stats: tracking variables */
    long diff_sum = 0;

    for (size_t i = 1; i < num_pixels; i++){
        for (int c = 0; c < img->layers; c++){
            size_t idx = i * img->layers + c;
            uint8_t curr = img->data[idx] / 2;
            int16_t diff = (int16_t) curr - (int16_t) prev[c];
            uint8_t folded = fold_value(diff);

            /* Collect stats */
            if (g_stats_enabled){
                int level = find_level(folded, &q);
                g_stats.level_counts[level]++;
                g_stats.level_bits[level] += (level < 2) ? (level + 2) : (level + 3);
                g_stats.level_bits[level] += q.bits[level];
                g_stats.diff_histogram[folded]++;
                if (diff < g_stats.min_diff) g_stats.min_diff = diff;
                if (diff > g_stats.max_diff) g_stats.max_diff = diff;
                diff_sum += (diff < 0) ? -diff : diff;
            }

            vlc_encode_value(bw, folded, &q);
            prev[c] = curr;
        }
    }

    log_debug("All pixels encoded");
    bitwriter_flush(bw);

    if (g_stats_enabled)
        time_write_start = get_time_ms();

    fwrite(buf->data, 1, buf->size, f);

    size_t header_size = 2 + 2 + 2 + 1 + q.num_levels + img->layers;
    size_t compressed_size = header_size + buf->size;
    size_t original_size = total_values;
    g_compression_ratio = (float) compressed_size / (float) original_size * 100.0f;

    /* Finalize stats */
    if (g_stats_enabled){
        double time_end = get_time_ms();
        size_t diff_total = total_values - img->layers;

        g_stats.header_size = header_size;
        g_stats.payload_size = buf->size;
        g_stats.compressed_size = compressed_size;
        g_stats.compression_ratio = g_compression_ratio;
        g_stats.bits_per_pixel = (float) (compressed_size * 8) / (float) num_pixels;
        g_stats.bits_per_value = (float) (buf->size * 8) / (float) diff_total;
        g_stats.space_saved = (long) original_size - (long) compressed_size;

        /* Level percentages */
        for (int i = 0; i < q.num_levels; i++)
            g_stats.level_percents[i] = (float) g_stats.level_counts[i] / (float) diff_total * 100.0f;

        /* Difference stats */
        g_stats.avg_diff = (float) diff_sum / (float) diff_total;
        g_stats.entropy = calculate_entropy(g_stats.diff_histogram, diff_total);

        /* Timing */
        g_stats.time_encode_ms = time_write_start - time_encode_start;
        g_stats.time_write_ms = time_end - time_write_start;
        g_stats.time_total_ms = time_end - time_start;
        g_stats.throughput_mpps = (double) num_pixels / g_stats.time_total_ms / 1000.0;
        g_stats.throughput_mbps = (double) original_size / g_stats.time_total_ms / 1000.0;

        g_stats.is_lossless = 0; /* DIF uses 7-bit precision */
    }

    log_info("DIF encoded: %zu bytes -> %zu bytes (%.1f%%)", original_size, compressed_size,
             g_compression_ratio);

    bitwriter_free(bw);
    dif_free_buffer(buf);
    fclose(f);

    return DIF_OK;
}

// Load a DIF image
Image* dif_load(const char* filepath){
    log_info("Decoding DIF: %s", filepath);

    FILE* f = fopen(filepath, "rb");
    if (!f){
        log_error("Cannot open file: %s", filepath);
        return NULL;
    }

    uint16_t magic;
    if (fread(&magic, 2, 1, f) != 1){
        log_error("Failed to read magic number");
        fclose(f);
        return NULL;
    }

    uint8_t layers;
    if (magic == DIF_MAGIC_GRAY)
        layers = 1;
    else if (magic == DIF_MAGIC_RGB)
        layers = 3;
    else{
        log_error("Invalid DIF magic: 0x%04X", magic);
        fclose(f);
        return NULL;
    }

    uint16_t width, height;
    if (fread(&width, 2, 1, f) != 1 || fread(&height, 2, 1, f) != 1){
        log_error("Failed to read dimensions");
        fclose(f);
        return NULL;
    }

    log_debug("Dimensions: %dx%d", width, height);

    uint8_t num_levels;
    if (fread(&num_levels, 1, 1, f) != 1){
        log_error("Failed to read quantizer level count");
        fclose(f);
        return NULL;
    }

    if (num_levels > DIF_MAX_LEVELS){
        log_error("Invalid quantizer levels: %d", num_levels);
        fclose(f);
        return NULL;
    }

    uint8_t bits[DIF_MAX_LEVELS];
    if (fread(bits, 1, num_levels, f) != num_levels){
        log_error("Failed to read quantizer bits");
        fclose(f);
        return NULL;
    }

    Quantizer q = quantizer_from_bits(num_levels, bits);
    log_debug("Quantizer: %d levels, bits=[%d,%d,%d,%d]", num_levels, q.bits[0], q.bits[1],
              q.bits[2], q.bits[3]);

    uint8_t first_reduced[3];
    if (fread(first_reduced, 1, layers, f) != layers){
        log_error("Failed to read first pixel(s)");
        fclose(f);
        return NULL;
    }

    log_debug("First pixels (reduced): %d %d %d", first_reduced[0],
              layers > 1 ? first_reduced[1] : 0, layers > 2 ? first_reduced[2] : 0);

    long data_start = ftell(f);
    fseek(f, 0, SEEK_END);
    long file_end = ftell(f);
    fseek(f, data_start, SEEK_SET);

    size_t compressed_size = (size_t) (file_end - data_start);
    log_debug("Compressed data: %zu bytes", compressed_size);

    uint8_t* compressed = malloc(compressed_size);
    if (!compressed){
        log_error("Failed to allocate memory for compressed data");
        fclose(f);
        return NULL;
    }

    if (fread(compressed, 1, compressed_size, f) != compressed_size){
        log_error("Failed to read compressed data");
        free(compressed);
        fclose(f);
        return NULL;
    }
    fclose(f);

    Image* img = dif_create_image(width, height, layers);
    if (!img){
        free(compressed);
        return NULL;
    }

    BitReader* br = bitreader_create(compressed, compressed_size);
    if (!br){
        log_error("Failed to create bit reader");
        free(compressed);
        dif_free_image(img);
        return NULL;
    }

    size_t num_pixels = (size_t) width * height;

    uint8_t prev[3];
    for (int c = 0; c < layers; c++){
        prev[c] = first_reduced[c];
        img->data[c] = prev[c] * 2;
    }

    for (size_t i = 1; i < num_pixels; i++){
        for (int c = 0; c < layers; c++){
            uint8_t folded = vlc_decode_value(br, &q);
            int16_t diff = unfold_value(folded);
            prev[c] = (uint8_t) ((int16_t) prev[c] + diff);

            size_t idx = i * layers + c;
            img->data[idx] = prev[c] * 2;
        }
    }

    log_debug("All pixels decoded");

    bitreader_free(br);
    free(compressed);

    log_info("DIF decoded: %dx%d, %d layer(s)", width, height, layers);
    return img;
}

// Convert PNM to DIF
int pnmtodif(const char* pnm_path, const char* dif_path){
    log_info("Converting PNM->DIF: %s -> %s", pnm_path, dif_path);

    Image* img = dif_load_pnm(pnm_path);
    if (!img){
        log_error("Failed to load PNM");
        return DIF_ERR_FILE;
    }

    int result = dif_save(img, dif_path);
    dif_free_image(img);

    if (result == DIF_OK)
        log_info("Conversion successful, ratio: %.1f%%", g_compression_ratio);

    return result;
}

// Convert DIF to PNM
int diftopnm(const char* dif_path, const char* pnm_path){
    log_info("Converting DIF->PNM: %s -> %s", dif_path, pnm_path);

    Image* img = dif_load(dif_path);
    if (!img){
        log_error("Failed to load DIF");
        return DIF_ERR_FILE;
    }

    int result = dif_save_pnm(img, pnm_path);
    dif_free_image(img);

    if (result == DIF_OK)
        log_info("Conversion successful");

    return result;
}

// Get last compression ratio
float dif_get_compression_ratio(void){
    return g_compression_ratio;
}

// Get detailed statistics from last encode/decode operation
const DIFStats* dif_get_stats(void){
    return &g_stats;
}

// Enable/disable detailed statistics collection
void dif_set_stats_enabled(int enable){
    g_stats_enabled = enable;
    if (enable)
        reset_stats();
}

// Format bytes to human readable string
static void format_bytes(size_t bytes, char* buf, size_t buf_size){
    if (bytes >= 1024 * 1024)
        snprintf(buf, buf_size, "%.2f MB", (double) bytes / (1024 * 1024));
    else if (bytes >= 1024)
        snprintf(buf, buf_size, "%.2f KB", (double) bytes / 1024);
    else
        snprintf(buf, buf_size, "%zu B", bytes);
}

// Print formatted statistics to stdout
void dif_print_stats(const DIFStats* stats, int detailed){
    if (!stats)
        return;

    char orig_str[32], comp_str[32], saved_str[32];
    format_bytes(stats->original_size, orig_str, sizeof(orig_str));
    format_bytes(stats->compressed_size, comp_str, sizeof(comp_str));

    log_info("--- Compression Statistics ---");
    log_info("  Image: %ux%u, %zu pixels (%s)", stats->width, stats->height,
             stats->total_pixels, stats->layers == 1 ? "grayscale" : "RGB");
    log_info("  Original: %s | Compressed: %s", orig_str, comp_str);
    log_info("  Header: %zu B | Payload: %zu B", stats->header_size, stats->payload_size);

    if (stats->space_saved >= 0){
        format_bytes((size_t) stats->space_saved, saved_str, sizeof(saved_str));
        log_info("  Saved: %s (%.2f%%)", saved_str, 100.0f - stats->compression_ratio);
    }
    else{
        format_bytes((size_t) (-stats->space_saved), saved_str, sizeof(saved_str));
        log_info("  Overhead: +%s (%.2f%%)", saved_str, stats->compression_ratio - 100.0f);
    }

    log_info("  Bits/pixel: %.3f | Bits/value: %.3f | Entropy: %.3f bits",
             stats->bits_per_pixel, stats->bits_per_value, stats->entropy);

    if (detailed){
        log_info("--- VLC Level Distribution ---");
        log_info("  L0 (2 bits): %8zu (%5.1f%%)", stats->level_counts[0], stats->level_percents[0]);
        log_info("  L1 (4 bits): %8zu (%5.1f%%)", stats->level_counts[1], stats->level_percents[1]);
        log_info("  L2 (7 bits): %8zu (%5.1f%%)", stats->level_counts[2], stats->level_percents[2]);
        log_info("  L3 (11 bits): %7zu (%5.1f%%)", stats->level_counts[3], stats->level_percents[3]);

        log_info("--- Difference Analysis ---");
        log_info("  Range: [%d, %d] | Avg |diff|: %.2f", stats->min_diff, stats->max_diff, stats->avg_diff);
    }
}

// Print timing information
void dif_print_timing(const DIFStats* stats){
    if (!stats || stats->time_total_ms <= 0)
        return;

    double pct_read = (stats->time_read_ms / stats->time_total_ms) * 100.0;
    double pct_encode = (stats->time_encode_ms / stats->time_total_ms) * 100.0;
    double pct_write = (stats->time_write_ms / stats->time_total_ms) * 100.0;

    log_info("--- Timing ---");
    log_info("  Read: %.3f ms (%.1f%%) | Encode: %.3f ms (%.1f%%) | Write: %.3f ms (%.1f%%)",
             stats->time_read_ms, pct_read,
             stats->time_encode_ms, pct_encode,
             stats->time_write_ms, pct_write);
    log_info("  Total: %.3f ms | Throughput: %.2f Mpx/s (%.2f MB/s)",
             stats->time_total_ms, stats->throughput_mpps, stats->throughput_mbps);
}