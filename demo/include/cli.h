//Command line interface for DIF codec demo

#ifndef CLI_H
#define CLI_H

#include <stdbool.h>

#define CLI_OK 0          // Success
#define CLI_ERR_ARGS 1    // Invalid arguments
#define CLI_ERR_FILE 2    // File error
#define CLI_ERR_CONVERT 3 // Conversion error
#define CLI_ERR_MEMORY 4  // Memory allocation error

//Command line options structure
typedef struct {
    bool help;      // Show help flag
    bool version;   // Show version flag
    int verbose;    // Verbose level (0=off, 1=info, 2=debug, 3=trace)
    bool timing;    // Show timing flag
    bool force;     // Force overwrite flag
    bool stats;     // Show statistics flag
    char* viewer;   // Viewer command
    char* output;   // Output file path
    char** files;   // Input files array
    int file_count; // Number of input files
} Options;

// Display help message
void cli_show_help(const char* prog_name);

// Display version information
void cli_show_version(void);

//Parse command line arguments
int cli_parse_args(int argc, char* argv[], Options* opts);

// Initialize options with default values
void cli_init_options(Options* opts);

#endif /* CLI_H */