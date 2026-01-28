#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <atomic>
#include <mutex>


// C linkage for assembly function declarations
extern "C" {
    // Random buffer fill from wiper.asm
    void asm_fill_random_buffer(uint8_t* buffer, uint64_t size);
    
    // Recovery functions from recovery.asm
    int64_t scan_disk_for_signatures(const char* device_path, uint64_t start_pos, uint64_t scan_length);
    int64_t carve_file_from_buffer(uint8_t* buffer, uint64_t size, uint64_t offset, uint64_t file_type);
    int64_t get_file_type_from_signature(uint8_t* buffer);
    int64_t find_next_signature(uint8_t* buffer, uint64_t size, uint64_t start_pos, uint64_t sig_type);
}

// C++ wrapper functions
namespace DataForgeX {
    enum WipeMethod {
        WIPE_ZEROS = 0,
        WIPE_RANDOM = 1,
        WIPE_DOD5220 = 2,
        WIPE_GUTMANN = 3
    };
    
    enum FileType {
        TYPE_UNKNOWN = 0,
        TYPE_JPEG = 1,
        TYPE_PNG = 2,
        TYPE_PDF = 3,
        TYPE_ZIP = 4,
        TYPE_ELF = 5,
        TYPE_PE_EXE = 6
    };
    
    struct FileInfo {
        uint64_t offset;
        uint64_t size;
        FileType type;
        std::string type_name;
    };
    
    // File wiper interface
    bool wipeFile(const std::string& filepath, WipeMethod method, uint64_t file_size = 0);
    bool wipeDirectory(const std::string& dirpath, WipeMethod method);
    
    // Data recovery interface
    std::vector<FileInfo> scanDisk(const std::string& device_path, uint64_t start_offset = 0, uint64_t scan_length = 0xFFFFFFFFFFFFFFFFULL);
    bool carveFile(const std::string& device_path, uint64_t offset, uint64_t size, const std::string& output_path);
    
    // Helper functions
    std::string getFileTypeString(FileType type);
    uint64_t getFileSize(const std::string& filepath);
    bool freeDiskSpace(const std::string& mount_point, WipeMethod method);
    
    // Logging functions
    bool initializeLogging(const std::string& log_path);
    void logMessage(const std::string& level, const std::string& message);
    void shutdownLogging();
    
    void initializeBackend(const std::string& log_directory);
    void shutdownBackend();
    
    // File browser interface
    std::string openFileDialog(const std::string& title = "Select a file");
    std::string saveFileDialog(const std::string& title, const std::string& default_filename, const std::string& filter_desc, const std::string& filter_ext);
    
    const int MAX_DETECTED_FILES = 100;
    
    struct DetectedFileSignature {
        uint64_t offset;
        uint64_t size;
        uint32_t file_type;
        uint8_t confidence;
    };
    
    // Global array for assembly to populate (will be filled by scan_disk_for_signatures)
    extern DetectedFileSignature detected_files[MAX_DETECTED_FILES];
    extern int detected_file_count;
    // Added global scan progress variable for GUI to read (thread-safe)
    extern std::atomic<float> scan_progress;
    
    // Global storage for scan results (accessible by server)
    extern std::vector<FileInfo> g_scan_results;
    extern std::atomic<bool> g_scan_complete;
    extern std::string g_current_device_path;
    extern std::mutex g_results_mutex;

}
