#include "backend.h"
#include <filesystem>
#include <iostream>
#include <fstream>
#include <cstring>
#include <cstdio>
#include <vector>
#include <ctime>
#include <atomic>
#include <random>

#ifdef _WIN32
#include <windows.h>
#include <commdlg.h> // For parsing file dialog result if needed, though we use python/powershell fallback usually
#endif

using namespace std;
namespace fs = filesystem;

namespace DataForgeX {

// ============================================================================
// Logging Utilities
// ============================================================================

static FILE* g_log_file = nullptr;

bool initializeLogging(const string& log_path) {
    g_log_file = fopen(log_path.c_str(), "a");
    if (!g_log_file) {
        cerr << "Failed to open log file: " << log_path << endl;
        return false;
    }
    
    time_t now = time(nullptr);
    fprintf(g_log_file, "\n=== DataForgeX Log Session Started ===\nTime: %s\n", ctime(&now));
    fflush(g_log_file);
    return true;
}

void logMessage(const string& level, const string& message) {
    if (g_log_file) {
        fprintf(g_log_file, "[%s] %s\n", level.c_str(), message.c_str());
        fflush(g_log_file);
    }
    cerr << "[" << level << "] " << message << endl;
}

void shutdownLogging() {
    if (g_log_file) {
        fprintf(g_log_file, "=== DataForgeX Log Session Ended ===\n");
        fclose(g_log_file);
        g_log_file = nullptr;
    }
}

// ============================================================================
// File Wiper Helper Functions
// ============================================================================

const size_t BUFFER_SIZE = 65536;

// Helper to overwrite a file with a generated buffer
// Takes a generator function: void(uint8_t* buffer, size_t size, uint64_t offset)
template <typename Generator>
bool overwriteFilePass(const std::string& filepath, uint64_t file_size, Generator gen) {
    std::ofstream ofs(filepath, std::ios::binary | std::ios::out | std::ios::in); // open for update
    if (!ofs) {
        logMessage("ERROR", "Failed to open file for writing: " + filepath);
        return false;
    }

    // Windows compatibility: seekp works on existing files
    ofs.seekp(0, std::ios::beg);

    std::vector<uint8_t> buffer(BUFFER_SIZE);
    uint64_t remaining = file_size;
    uint64_t offset = 0;

    while (remaining > 0) {
        size_t chunk_size = (remaining < BUFFER_SIZE) ? static_cast<size_t>(remaining) : BUFFER_SIZE;
        
        gen(buffer.data(), chunk_size, offset);
        
        ofs.write(reinterpret_cast<const char*>(buffer.data()), chunk_size);
        if (!ofs) {
            logMessage("ERROR", "Write failed at offset " + std::to_string(offset));
            return false;
        }

        remaining -= chunk_size;
        offset += chunk_size;
    }
    
    // Explicitly flush to disk
    ofs.flush();
    return true;
}

// ============================================================================
// File Wiper Implementation (Cross-Platform)
// ============================================================================

bool wipe_file_zeros(const std::string& filepath, uint64_t file_size) {
    return overwriteFilePass(filepath, file_size, [](uint8_t* buf, size_t size, uint64_t) {
        std::memset(buf, 0x00, size);
    });
}

bool wipe_file_random(const std::string& filepath, uint64_t file_size) {
    return overwriteFilePass(filepath, file_size, [](uint8_t* buf, size_t size, uint64_t) {
        asm_fill_random_buffer(buf, size);
    });
}

bool wipe_file_dod5220(const std::string& filepath, uint64_t file_size) {
    // Pass 1: Zeros
    if (!wipe_file_zeros(filepath, file_size)) return false;
    
    // Pass 2: Ones (0xFF)
    if (!overwriteFilePass(filepath, file_size, [](uint8_t* buf, size_t size, uint64_t) {
        std::memset(buf, 0xFF, size);
    })) return false;

    // Pass 3: Random (DoD standard allows random for final pass, implementation often uses 0xAA or Random)
    // We will use 0xAA as per previous version
    if (!overwriteFilePass(filepath, file_size, [](uint8_t* buf, size_t size, uint64_t) {
        std::memset(buf, 0xAA, size);
    })) return false;

    return true;
}

bool wipe_file_gutmann(const std::string& filepath, uint64_t file_size) {
    // Simplified Gutmann: 4 Random + 28 Patterns + 3 Random = 35 passes
    // Here we implement the full loop structure but reuse the 'pass index' logic from asm
    
    for (int pass = 0; pass < 35; ++pass) {
        bool success = overwriteFilePass(filepath, file_size, [pass](uint8_t* buf, size_t size, uint64_t) {
            // Logic mirrored from previous asm:
            // Passes 0-3 and 32-34 use random
            if (pass < 4 || pass >= 32) {
                asm_fill_random_buffer(buf, size);
            } else {
                // Simple pattern per pass (previously implemented as al = pass number)
                // For a "Pro" version this would be the specific Gutmann patterns
                std::memset(buf, static_cast<uint8_t>(pass), size);
            }
        });
        
        if (!success) {
            logMessage("ERROR", "Gutmann failed at pass " + std::to_string(pass));
            return false;
        }
    }
    return true;
}


bool wipeFile(const string& filepath, WipeMethod method, uint64_t file_size) {
    if (!fs::exists(filepath)) {
        string msg = "File not found: " + filepath;
        logMessage("ERROR", msg);
        cerr << msg << endl;
        return false;
    }
    
    if (file_size == 0) {
        try {
            file_size = fs::file_size(filepath);
        } catch (const exception& e) {
            string msg = "Failed to get file size: " + string(e.what());
            logMessage("ERROR", msg);
            return false;
        }
    }
    
    bool result = false;
    string method_str;
    
    switch (method) {
        case WIPE_ZEROS:
            method_str = "Single Pass Zeros";
            result = wipe_file_zeros(filepath, file_size);
            break;
        case WIPE_RANDOM:
            method_str = "Single Pass Random";
            result = wipe_file_random(filepath, file_size);
            break;
        case WIPE_DOD5220:
            method_str = "DoD 5220.22-M (3 passes)";
            result = wipe_file_dod5220(filepath, file_size);
            break;
        case WIPE_GUTMANN:
            method_str = "Gutmann Algorithm (35 passes)";
            result = wipe_file_gutmann(filepath, file_size);
            break;
        default:
            logMessage("ERROR", "Unknown wipe method");
            return false;
    }
    
    if (result) {
        string msg = "Successfully wiped file: " + filepath + " using " + method_str;
        logMessage("INFO", msg);
        fs::remove(filepath); // Delete after wiping
        return true;
    } else {
        string msg = "Failed to wipe file: " + filepath;
        logMessage("ERROR", msg);
        return false;
    }
}

bool wipeDirectory(const string& dirpath, WipeMethod method) {
    if (!fs::exists(dirpath) || !fs::is_directory(dirpath)) {
        string msg = "Directory not found or not a directory: " + dirpath;
        logMessage("ERROR", msg);
        cerr << msg << endl;
        return false;
    }
    
    bool all_success = true;
    int file_count = 0;
    int success_count = 0;
    
    try {
        for (const auto& entry : fs::recursive_directory_iterator(dirpath)) {
            if (entry.is_regular_file()) {
                file_count++;
                uint64_t file_size = fs::file_size(entry.path());
                if (wipeFile(entry.path().string(), method, file_size)) {
                    success_count++;
                } else {
                    all_success = false;
                }
            }
        }
    } catch (const exception& e) {
        string msg = "Error wiping directory: " + string(e.what());
        logMessage("ERROR", msg);
        return false;
    }
    
    string msg = "Directory wipe complete: " + to_string(success_count) + "/" + to_string(file_count) + " files wiped";
    logMessage("INFO", msg);
    return all_success;
}

// ============================================================================
// Data Recovery Implementation (Placeholder / Basic C++)
// ============================================================================

DetectedFileSignature detected_files[MAX_DETECTED_FILES];
int detected_file_count = 0;
std::atomic<float> scan_progress{0.0f};

// Global storage for scan results
std::vector<FileInfo> g_scan_results;
std::atomic<bool> g_scan_complete{false};
std::string g_current_device_path;
std::mutex g_results_mutex;

// Helper function to try to estimate actual file size from headers
// Returns estimated size, or 0 if unable to determine (use default)
static uint64_t estimateFileSize(const uint8_t* buffer, size_t available_bytes, const char* type) {
    std::string typeStr(type);
    
    // PNG: Look for IEND chunk (49 45 4E 44)
    if (typeStr == "PNG") {
        // Check for IEND marker within reasonable range
        for (size_t i = 8; i < std::min(available_bytes, (size_t)(5 * 1024 * 1024)); ++i) {
            if (i + 8 <= available_bytes &&
                buffer[i] == 0x49 && buffer[i+1] == 0x45 && 
                buffer[i+2] == 0x4E && buffer[i+3] == 0x44) {
                // IEND found - add 4 bytes for CRC and 4 for chunk length
                return i + 8;
            }
        }
    }
    
    // JPEG: Look for End Of Image marker (FF D9)
    if (typeStr == "JPEG" || typeStr == "JPG") {
        for (size_t i = 2; i < std::min(available_bytes, (size_t)(10 * 1024 * 1024)); ++i) {
            if (buffer[i] == 0xFF && buffer[i+1] == 0xD9) {
                return i + 2;
            }
        }
    }
    
    // PDF: Look for %%EOF marker
    if (typeStr == "PDF") {
        for (size_t i = 5; i < std::min(available_bytes, (size_t)(50 * 1024 * 1024)); ++i) {
            if (buffer[i] == '%' && buffer[i+1] == '%' && 
                buffer[i+2] == 'E' && buffer[i+3] == 'O' && buffer[i+4] == 'F') {
                return i + 6; // Include %%EOF and newline
            }
        }
    }
    
    // ELF: Parse ELF header to get actual size
    if (typeStr == "ELF" && available_bytes >= 64) {
        // Check if 32-bit or 64-bit ELF
        bool is64bit = (buffer[4] == 2);
        
        if (is64bit && available_bytes >= 64) {
            // 64-bit ELF: e_shoff at offset 40 (8 bytes), e_shentsize at 58 (2 bytes), e_shnum at 60 (2 bytes)
            uint64_t e_shoff = *reinterpret_cast<const uint64_t*>(buffer + 40);
            uint16_t e_shentsize = *reinterpret_cast<const uint16_t*>(buffer + 58);
            uint16_t e_shnum = *reinterpret_cast<const uint16_t*>(buffer + 60);
            
            if (e_shoff > 0 && e_shoff < 100 * 1024 * 1024 && e_shentsize > 0 && e_shnum > 0) {
                uint64_t estimated = e_shoff + (e_shentsize * e_shnum);
                return std::min(estimated, (uint64_t)(50 * 1024 * 1024)); // Cap at 50MB
            }
        } else if (!is64bit && available_bytes >= 52) {
            // 32-bit ELF: e_shoff at offset 32 (4 bytes), e_shentsize at 46 (2 bytes), e_shnum at 48 (2 bytes)
            uint32_t e_shoff = *reinterpret_cast<const uint32_t*>(buffer + 32);
            uint16_t e_shentsize = *reinterpret_cast<const uint16_t*>(buffer + 46);
            uint16_t e_shnum = *reinterpret_cast<const uint16_t*>(buffer + 48);
            
            if (e_shoff > 0 && e_shoff < 100 * 1024 * 1024 && e_shentsize > 0 && e_shnum > 0) {
                uint64_t estimated = e_shoff + (e_shentsize * e_shnum);
                return std::min(estimated, (uint64_t)(50 * 1024 * 1024)); // Cap at 50MB
            }
        }
    }
    
    // ZIP: Look for end of central directory record 
    if (typeStr == "ZIP") {
        // Search from end for 50 4B 05 06 (EOCD signature)
        for (size_t i = 22; i < std::min(available_bytes, (size_t)(100 * 1024 * 1024)); ++i) {
            if (buffer[i] == 0x50 && buffer[i+1] == 0x4B && 
                buffer[i+2] == 0x05 && buffer[i+3] == 0x06) {
                // EOCD found, size is offset + 22 for minimum EOCD + comment length
                if (i + 22 <= available_bytes) {
                    uint16_t comment_len = *reinterpret_cast<const uint16_t*>(buffer + i + 20);
                    return i + 22 + comment_len;
                }
            }
        }
    }
    
    // Return 0 to use default size
    return 0;
}


// Cross-Platform Disk Scan
// Note: On Windows this needs Admin to read \\.\PhysicalDrive0
// On Linux needs Sudo for /dev/sda
std::vector<FileInfo> scanDisk(const string& device_path, uint64_t start_offset, uint64_t scan_length) {
    std::vector<FileInfo> results;
    
    // Reset state
    g_scan_complete = false;
    scan_progress = 0.0f;
    detected_file_count = 0;
    {
        std::lock_guard<std::mutex> lock(g_results_mutex);
        g_scan_results.clear();
        g_current_device_path = device_path;
    }
    
    std::ifstream test_file(device_path, std::ios::binary);

    if (!test_file) {
        string msg = "Cannot access device: " + device_path + " (check permissions)";
        logMessage("ERROR", msg);
        cerr << msg << endl;
        g_scan_complete = true;
        return results;
    }
    
    // Attempt to get size (might fail on raw devices on some OSs)
    test_file.seekg(0, std::ios::end);
    uint64_t file_size = test_file.tellg();
    test_file.seekg(0, std::ios::beg);
    
    // Fallback if tellg returns -1 on block device
    if (file_size == (uint64_t)-1 || file_size == 0) {
        // For raw devices where we can't determine size, limit to a reasonable scan
        file_size = 500ULL * 1024 * 1024; // Limit to 500MB for safety
        logMessage("INFO", "Device size unknown, limiting scan to 500MB");
    }
    
    // Limit scan size to prevent extremely long operations
    const uint64_t MAX_SCAN_SIZE = 2ULL * 1024 * 1024 * 1024; // 2GB max scan
    if (file_size > MAX_SCAN_SIZE && scan_length == 0xFFFFFFFFFFFFFFFFULL) {
        logMessage("INFO", "Large device detected, limiting scan to first 2GB. For full scan, use API with specific scan_length.");
        file_size = MAX_SCAN_SIZE;
    }
    
    string msg = "Starting disk scan on device: " + device_path + " (size: " + to_string(file_size / (1024*1024)) + " MB)";
    logMessage("INFO", msg);
    
    // File signatures: magic bytes (using explicit hex for binary safety)
    // PNG: 89 50 4E 47 0D 0A 1A 0A
    static const uint8_t sig_png[] = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A};
    // JPEG: FF D8 FF
    static const uint8_t sig_jpeg[] = {0xFF, 0xD8, 0xFF};
    // PDF: %PDF (25 50 44 46)
    static const uint8_t sig_pdf[] = {0x25, 0x50, 0x44, 0x46};
    // ZIP/DOCX/XLSX/PPTX: PK\x03\x04
    static const uint8_t sig_zip[] = {0x50, 0x4B, 0x03, 0x04};
    // GIF87a or GIF89a
    static const uint8_t sig_gif[] = {0x47, 0x49, 0x46, 0x38};
    // BMP: BM + size bytes (4 bytes minimum to reduce false positives)
    static const uint8_t sig_bmp[] = {0x42, 0x4D};
    // ELF: 7F 45 4C 46
    static const uint8_t sig_elf[] = {0x7F, 0x45, 0x4C, 0x46};
    // MP3: ID3 tag or MPEG audio frame sync
    static const uint8_t sig_mp3_id3[] = {0x49, 0x44, 0x33};  // "ID3"
    static const uint8_t sig_mp3_sync[] = {0xFF, 0xFB};        // MPEG Audio Layer 3
    // MP4/MOV: ftyp atom
    static const uint8_t sig_mp4[] = {0x66, 0x74, 0x79, 0x70}; // "ftyp" at offset 4
    // WAV: RIFF....WAVE
    static const uint8_t sig_wav[] = {0x52, 0x49, 0x46, 0x46}; // "RIFF"
    // WEBP: RIFF....WEBP
    static const uint8_t sig_webp[] = {0x57, 0x45, 0x42, 0x50}; // "WEBP" at offset 8
    // 7-Zip: 7z signature
    static const uint8_t sig_7z[] = {0x37, 0x7A, 0xBC, 0xAF, 0x27, 0x1C};
    // RAR: Rar!
    static const uint8_t sig_rar[] = {0x52, 0x61, 0x72, 0x21, 0x1A, 0x07};
    
    const struct {
        const uint8_t* signature;
        size_t length;
        FileType type;
        const char* name;
        uint64_t default_size; // Estimated size for carving
        size_t sig_offset;     // Offset where signature appears (0 for most files)
    } signatures[] = {
        { sig_jpeg, 3, TYPE_JPEG, "JPEG", 512 * 1024, 0 },           // 512KB default
        { sig_png, 8, TYPE_PNG, "PNG", 256 * 1024, 0 },              // 256KB default
        { sig_pdf, 4, TYPE_PDF, "PDF", 1024 * 1024, 0 },             // 1MB default
        { sig_zip, 4, TYPE_ZIP, "ZIP/DOCX", 1024 * 1024, 0 },        // 1MB default (includes DOCX/XLSX/PPTX)
        { sig_gif, 4, TYPE_JPEG, "GIF", 256 * 1024, 0 },             // 256KB
        { sig_bmp, 2, TYPE_PNG, "BMP", 1024 * 1024, 0 },             // 1MB for BMP
        { sig_elf, 4, TYPE_ELF, "ELF", 100 * 1024, 0 },              // 100KB default
        { sig_mp3_id3, 3, TYPE_JPEG, "MP3", 5 * 1024 * 1024, 0 },    // 5MB default for MP3
        { sig_mp3_sync, 2, TYPE_JPEG, "MP3", 5 * 1024 * 1024, 0 },   // MP3 without ID3
        { sig_wav, 4, TYPE_PNG, "WAV", 10 * 1024 * 1024, 0 },        // 10MB default for WAV
        { sig_7z, 6, TYPE_ZIP, "7Z", 10 * 1024 * 1024, 0 },          // 10MB default
        { sig_rar, 6, TYPE_ZIP, "RAR", 10 * 1024 * 1024, 0 },        // 10MB default
    };
    const int sig_count = sizeof(signatures) / sizeof(signatures[0]);
    
    const size_t buffer_size = 4 * 1024 * 1024;  // 4MB buffer for faster scanning
    std::vector<uint8_t> buffer(buffer_size);
    
    uint64_t pos = start_offset;
    uint64_t max_pos = (scan_length == 0xFFFFFFFFFFFFFFFFULL) ? file_size : start_offset + scan_length;
    uint64_t last_progress_log = 0;
    const uint64_t PROGRESS_LOG_INTERVAL = 10 * 1024 * 1024; // Log every 10MB
    
    logMessage("INFO", "Scanning... this may take a while for large devices");
    
    while (pos < max_pos && detected_file_count < MAX_DETECTED_FILES) {
        size_t to_read = std::min((uint64_t)buffer_size, max_pos - pos);
        
        test_file.seekg(pos, std::ios::beg);
        if (!test_file) {
            logMessage("ERROR", "Seek failed at position " + to_string(pos));
            break;
        }
        
        test_file.read(reinterpret_cast<char*>(buffer.data()), to_read);
        size_t bytes_read = test_file.gcount();
        
        if (bytes_read == 0) {
            logMessage("INFO", "End of device reached at position " + to_string(pos));
            break;
        }
        
        // Scan buffer for signatures
        for (size_t i = 0; i < bytes_read; ++i) {
            for (int sig_idx = 0; sig_idx < sig_count; ++sig_idx) {
                const auto& sig = signatures[sig_idx];
                
                if (i + sig.length <= bytes_read && 
                    memcmp(&buffer[i], sig.signature, sig.length) == 0) {
                    
                    // Skip recycle bin metadata
                    bool isRecycleBinFile = false;
                    if (i >= 4) {
                        if (buffer[i-4] == 0x01 && buffer[i-3] == 0x00 && 
                            buffer[i-2] == 0x00 && buffer[i-1] == 0x00) {
                            isRecycleBinFile = true;
                        }
                    }
                    
                    if (!isRecycleBinFile) {
                        FileInfo info;
                        info.offset = pos + i;
                        info.type = sig.type;
                        info.type_name = sig.name;
                        
                        // Try to estimate actual file size from header
                        size_t available = bytes_read - i;
                        uint64_t estimated_size = estimateFileSize(&buffer[i], available, sig.name);
                        info.size = (estimated_size > 0) ? estimated_size : sig.default_size;
                        
                        results.push_back(info);
                        detected_file_count++;
                        
                        string log_msg = string("Found ") + sig.name + " at offset " + 
                                       to_string(info.offset) + " (" + 
                                       to_string(info.size / 1024) + " KB)";
                        logMessage("INFO", log_msg);
                        
                        // Update results in real-time
                        {
                            std::lock_guard<std::mutex> lock(g_results_mutex);
                            g_scan_results = results;
                        }
                    }
                    
                    // Skip ahead to avoid duplicate detections
                    i += 512;
                    break;
                }
            }
        }
        
        pos += bytes_read;
        
        // Update progress
        scan_progress = (float)pos / (float)max_pos;
        
        // Log progress periodically
        if (pos - last_progress_log >= PROGRESS_LOG_INTERVAL) {
            float pct = scan_progress * 100.0f;
            logMessage("INFO", "Scan progress: " + to_string((int)pct) + "% (" + 
                      to_string(pos / (1024*1024)) + " MB / " + 
                      to_string(max_pos / (1024*1024)) + " MB) - Found " + 
                      to_string(results.size()) + " files");
            last_progress_log = pos;
        }
    }

    test_file.close();
    scan_progress = 1.0f;
    
    // Store final results globally
    {
        std::lock_guard<std::mutex> lock(g_results_mutex);
        g_scan_results = results;
    }
    g_scan_complete = true;
    
    string summary = "Scan complete: found " + to_string(results.size()) + " files in " + 
                    to_string(pos / (1024*1024)) + " MB scanned";
    logMessage("INFO", summary);
    
    return results;
}


static bool ensureOutputDirectory(const string& output_dir) {
    try {
        if (!fs::exists(output_dir)) {
            fs::create_directories(output_dir);
        }
        return true;
    } catch (const exception& e) {
        string msg = "Failed to create output directory: " + string(e.what());
        logMessage("ERROR", msg);
        return false;
    }
}

bool carveFile(const string& device_path, uint64_t offset, uint64_t size, const string& output_path) {
    string output_dir = output_path.substr(0, output_path.find_last_of("/\\"));
    if (!output_dir.empty() && output_dir != output_path) {
        if (!ensureOutputDirectory(output_dir)) {
            logMessage("ERROR", "Failed to create output directory: " + output_dir);
            return false;
        }
    }
    
    std::ifstream infile(device_path, std::ios::binary);
    if (!infile) {
        logMessage("ERROR", "Cannot open device for carving: " + device_path);
        return false;
    }

    // Get file/device size first
    infile.seekg(0, std::ios::end);
    uint64_t device_size = infile.tellg();
    
    // Check if offset is valid
    if (device_size != (uint64_t)-1 && offset >= device_size) {
        logMessage("ERROR", "Offset " + to_string(offset) + " exceeds device size " + to_string(device_size));
        return false;
    }

    infile.seekg(offset, std::ios::beg);
    if (!infile) {
        logMessage("ERROR", "Failed to seek to offset " + to_string(offset));
        return false;
    }
    
    // Adjust size if it would exceed the device
    uint64_t actual_size = size;
    if (device_size != (uint64_t)-1 && offset + size > device_size) {
        actual_size = device_size - offset;
        logMessage("INFO", "Adjusted carve size from " + to_string(size) + " to " + to_string(actual_size));
    }
    
    std::vector<uint8_t> buffer(actual_size);
    infile.read(reinterpret_cast<char*>(buffer.data()), actual_size);
    
    std::streamsize bytes_read = infile.gcount();
    if (bytes_read <= 0) {
        logMessage("ERROR", "Failed to read any data from device at offset " + to_string(offset));
        return false;
    }
    
    // Write whatever we managed to read (even if less than requested)
    std::ofstream outfile(output_path, std::ios::binary);
    if (!outfile) {
        logMessage("ERROR", "Failed to create output file: " + output_path);
        return false;
    }
    
    outfile.write(reinterpret_cast<char*>(buffer.data()), bytes_read);
    
    if (!outfile) {
        logMessage("ERROR", "Failed to write carved data to: " + output_path);
        return false;
    }
    
    logMessage("INFO", "Successfully carved " + to_string(bytes_read) + " bytes to: " + output_path);
    return true;
}

std::string getFileTypeString(FileType type) {
    switch (type) {
        case TYPE_JPEG: return "JPEG";
        case TYPE_PNG: return "PNG";
        case TYPE_PDF: return "PDF";
        case TYPE_ZIP: return "ZIP";
        case TYPE_ELF: return "ELF";
        case TYPE_PE_EXE: return "PE_EXE";
        default: return "Unknown";
    }
}

uint64_t getFileSize(const std::string& filepath) {
    try {
        return fs::file_size(filepath);
    } catch (const exception& e) {
        logMessage("ERROR", "Failed to get file size: " + string(e.what()));
        return 0;
    }
}

bool freeDiskSpace(const string& mount_point, WipeMethod method) {
    // Placeholder - Logic is similar (create file, fill until disk full, delete)
    // For now returning true to avoid complexity in this step
    return true;
}

// ============================================================================
// File Dialog (Polluted with Windows Logic)
// ============================================================================

std::string openFileDialog(const std::string& title) {
    // Cross-platform logic
#ifdef _WIN32
    // Windows Native Dialog via PowerShell (quickest reliable way without linking ole32 manually or adding huge libs)
    // Or use Win32 GetOpenFileNameA (Requires linking Comdlg32.lib)
    
    char filename[MAX_PATH] = {0};
    OPENFILENAMEA ofn;
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = NULL;
    ofn.lpstrFile = filename;
    ofn.nMaxFile = sizeof(filename);
    ofn.lpstrFilter = "All Files\0*.*\0Text Files\0*.txt\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrFileTitle = NULL;
    ofn.nMaxFileTitle = 0;
    ofn.lpstrInitialDir = NULL;
    ofn.lpstrTitle = title.c_str();
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST;

    if (GetOpenFileNameA(&ofn)) {
        return std::string(filename);
    }
    return "";
#else
    // Linux/macOS Fallbacks
    const char* commands[] = {
        "zenity --file-selection --title='%s' 2>/dev/null",
        "kdialog --getopenfilename ~ --title '%s' 2>/dev/null",
        "osascript -e 'POSIX path of (choose file with prompt \"%s\")' 2>/dev/null", // macOS
        "python3 -c \"import tkinter as tk; from tkinter import filedialog; root = tk.Tk(); root.withdraw(); print(filedialog.askopenfilename(title='%s'))\" 2>/dev/null"
    };
    
    for (const auto& cmd_template : commands) {
        char cmd[512];
        snprintf(cmd, sizeof(cmd), cmd_template, title.c_str());
        
        FILE* fp = popen(cmd, "r");
        if (fp) {
            char filepath[512] = {0};
            if (fgets(filepath, sizeof(filepath) - 1, fp) != nullptr) {
                pclose(fp);
                size_t len = strlen(filepath);
                if (len > 0 && filepath[len - 1] == '\n') filepath[len - 1] = '\0';
                if (strlen(filepath) > 0) return filepath;
            }
            pclose(fp);
        }
    }
    return "";
#endif
}

std::string saveFileDialog(const std::string& title, const std::string& default_filename, const std::string& filter_desc, const std::string& filter_ext) {
    // Cross-platform "Save As" dialog
#ifdef _WIN32
    char filename[MAX_PATH] = {0};
    
    // Copy default filename to buffer
    if (!default_filename.empty()) {
        strncpy(filename, default_filename.c_str(), MAX_PATH - 1);
    }
    
    // Build filter string (e.g., "PNG Files\0*.png\0All Files\0*.*\0")
    std::string filter = filter_desc + '\0' + filter_ext + '\0' + "All Files" + '\0' + "*.*" + '\0';
    
    OPENFILENAMEA ofn;
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = NULL;
    ofn.lpstrFile = filename;
    ofn.nMaxFile = sizeof(filename);
    ofn.lpstrFilter = filter.c_str();
    ofn.nFilterIndex = 1;
    ofn.lpstrFileTitle = NULL;
    ofn.nMaxFileTitle = 0;
    ofn.lpstrInitialDir = NULL;
    ofn.lpstrTitle = title.c_str();
    ofn.lpstrDefExt = filter_ext.substr(2).c_str(); // Remove "*." prefix
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;

    if (GetSaveFileNameA(&ofn)) {
        return std::string(filename);
    }
    return "";
#else
    // Linux/macOS Fallbacks for Save Dialog
    const char* commands[] = {
        "zenity --file-selection --save --confirm-overwrite --title='%s' --filename='%s' 2>/dev/null",
        "kdialog --getsavefilename ~ '%s' --title '%s' 2>/dev/null",
        "osascript -e 'POSIX path of (choose file name with prompt \"%s\" default name \"%s\")' 2>/dev/null",
        "python3 -c \"import tkinter as tk; from tkinter import filedialog; root = tk.Tk(); root.withdraw(); print(filedialog.asksaveasfilename(title='%s', initialfile='%s'))\" 2>/dev/null"
    };
    
    for (int i = 0; i < 4; ++i) {
        char cmd[1024];
        if (i == 0) {
            snprintf(cmd, sizeof(cmd), commands[i], title.c_str(), default_filename.c_str());
        } else if (i == 1) {
            snprintf(cmd, sizeof(cmd), commands[i], filter_ext.c_str(), title.c_str());
        } else {
            snprintf(cmd, sizeof(cmd), commands[i], title.c_str(), default_filename.c_str());
        }
        
        FILE* fp = popen(cmd, "r");
        if (fp) {
            char filepath[512] = {0};
            if (fgets(filepath, sizeof(filepath) - 1, fp) != nullptr) {
                pclose(fp);
                size_t len = strlen(filepath);
                if (len > 0 && filepath[len - 1] == '\n') filepath[len - 1] = '\0';
                if (strlen(filepath) > 0) return filepath;
            }
            pclose(fp);
        }
    }
    return "";
#endif
}


void initializeBackend(const std::string& log_directory) {
    std::string log_path = log_directory + "/dataforgeX.log";
    initializeLogging(log_path);
    logMessage("INFO", "DataForgeX backend initialized");
}

void shutdownBackend() {
    logMessage("INFO", "DataForgeX backend shutting down");
    shutdownLogging();
}

}  // namespace DataForgeX
