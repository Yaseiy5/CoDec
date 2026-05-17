// DIF (Differential Image Format) codec library

#ifndef DIF_H
#define DIF_H

#include <stddef.h>
#include <stdint.h>

#define DIF_OK 0       // Success
#define DIF_ERR_FILE 1 // File I/O error
#define DIF_ERR_MEM 2  // Memory allocation error
#define DIF_ERR_FMT 3  // Invalid format
#define DIF_ERR_ARG 4  // Invalid argument

#define DIF_MAX_LEVELS 16
#define DIF_HISTOGRAM_BINS 256

// DIF magic numbers
typedef enum{
    DIF_MAGIC_GRAY = 0xD1FF, // Grayscale image
    DIF_MAGIC_RGB = 0xD3FF   // RGB image
} DIFMagic;

// Detailed encoding/decoding statistics
typedef struct{
    /* Image info */
    uint32_t width;              // Image width
    uint32_t height;             // Image height
    uint8_t layers;              // Number of channels
    size_t total_pixels;         // Total pixel count
    size_t total_values;         // Total values (pixels * layers)

    /* Size statistics */
    size_t original_size;        // Original data size in bytes
    size_t compressed_size;      // Compressed data size in bytes
    size_t header_size;          // Header size in bytes
    size_t payload_size;         // Payload size in bytes
    float compression_ratio;     // Compression ratio (%)
    float bits_per_pixel;        // Average bits per pixel
    float bits_per_value;        // Average bits per value
    long space_saved;            // Bytes saved (can be negative)

    /* VLC level distribution */
    size_t level_counts[DIF_MAX_LEVELS];   // Values per VLC level
    float level_percents[DIF_MAX_LEVELS];  // Percentage per level
    size_t level_bits[DIF_MAX_LEVELS];     // Total bits per level
    uint8_t num_levels;                    // Number of VLC levels used

    /* Difference histogram */
    size_t diff_histogram[DIF_HISTOGRAM_BINS];  // Histogram of folded differences
    int16_t min_diff;            // Minimum difference
    int16_t max_diff;            // Maximum difference
    float avg_diff;              // Average absolute difference
    float entropy;               // Estimated entropy (bits/value)

    /* Timing (in milliseconds) */
    double time_total_ms;        // Total processing time
    double time_read_ms;         // File reading time
    double time_encode_ms;       // Encoding/decoding time
    double time_write_ms;        // File writing time
    double throughput_mpps;      // Throughput in megapixels/second
    double throughput_mbps;      // Throughput in MB/second

    /* Quality metrics (for decode) */
    int is_lossless;             // 1 if codec is lossless for this image
} DIFStats;

// Image structure
typedef struct{
    uint16_t width;  // Image width in pixels
    uint16_t height; // Image height in pixels
    uint8_t layers;  // Number of channels (1=gray, 3=RGB)
    uint8_t* data;   // Pixel data (row-major, interleaved)
} Image;

// Dynamic byte buffer
typedef struct{
    uint8_t* data;   // Buffer data
    size_t size;     // Current size
    size_t capacity; // Allocated capacity
} Buffer;

// VLC quantizer configuration
typedef struct{
    uint8_t num_levels;                  // Number of quantization levels
    uint8_t bits[DIF_MAX_LEVELS];        // Bits per level
    uint8_t offsets[DIF_MAX_LEVELS];     // Value offsets per level
    uint16_t bounds[DIF_MAX_LEVELS + 1]; // Interval bounds
} Quantizer;

// Bit-level writer (MSB first)
typedef struct{
    Buffer* buffer;       // Output buffer
    uint8_t current_byte; // Current byte being built
    uint8_t bit_pos;      // Current bit position (7=MSB)
} BitWriter;

// Bit-level reader (MSB first)
typedef struct{
    const uint8_t* data; // Input data
    size_t size;         // Data size
    size_t byte_pos;     // Current byte position
    uint8_t bit_pos;     // Current bit position (7=MSB)
} BitReader;

// Create a new image
Image* dif_create_image(uint16_t width, uint16_t height, uint8_t layers);

// Free an image
void dif_free_image(Image* img);

// Create a new buffer
Buffer* dif_create_buffer(size_t capacity);

// Free a buffer
void dif_free_buffer(Buffer* buf);

// Get default quantizer configuration
Quantizer dif_default_quantizer(void);

// Load a PNM image (PGM P5 or PPM P6)
Image* dif_load_pnm(const char* filepath);

// Save an image as PNM (PGM P5 or PPM P6)
int dif_save_pnm(const Image* img, const char* filepath);

// Load a DIF image
Image* dif_load(const char* filepath);

// Save an image as DIF
int dif_save(const Image* img, const char* filepath);

// Convert PNM to DIF
int pnmtodif(const char* pnm_path, const char* dif_path);

// Convert DIF to PNM
int diftopnm(const char* dif_path, const char* pnm_path);

// Get last compression ratio
float dif_get_compression_ratio(void);

// Get detailed statistics from last encode/decode operation
const DIFStats* dif_get_stats(void);

// Enable/disable detailed statistics collection
void dif_set_stats_enabled(int enable);

// Print formatted statistics to stdout
void dif_print_stats(const DIFStats* stats, int detailed);

// Print timing information
void dif_print_timing(const DIFStats* stats);

#endif /* DIF_H */