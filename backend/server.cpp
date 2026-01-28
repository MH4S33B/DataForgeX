#include "server.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <thread>
#include <cstring>
#include <algorithm>
#include <cctype>
#include <mutex>


#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
#define CLOSE_SOCKET closesocket
#define SOCKLEN_T int
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <fcntl.h>
#define CLOSE_SOCKET close
#define SOCKLEN_T socklen_t
#endif

#include "backend.h"

using namespace DataForgeX;

HttpServer::HttpServer(int port) : port_(port), running_(false), server_fd_(-1) {
#ifdef _WIN32
    WSADATA wsaData;
    WSAStartup(MAKEWORD(2, 2), &wsaData);
#endif
}

HttpServer::~HttpServer() {
    stop();
#ifdef _WIN32
    WSACleanup();
#endif
}

void HttpServer::start() {
    server_fd_ = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd_ == -1) {
        std::cerr << "Failed to create socket" << std::endl;
        return;
    }

    // Set SO_REUSEADDR
    int opt = 1;
#ifdef _WIN32
    setsockopt(server_fd_, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));
#else
    setsockopt(server_fd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
#endif

    sockaddr_in address;
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(port_);

    if (bind(server_fd_, (struct sockaddr*)&address, sizeof(address)) < 0) {
        std::cerr << "Bind failed" << std::endl;
        return;
    }

    if (listen(server_fd_, 10) < 0) {
        std::cerr << "Listen failed" << std::endl;
        return;
    }

    running_ = true;
    std::cout << "Server started on port " << port_ << std::endl;

    while (running_) {
        sockaddr_in client_addr;
        SOCKLEN_T client_len = sizeof(client_addr);
        int client_fd = accept(server_fd_, (struct sockaddr*)&client_addr, &client_len);

        if (client_fd < 0) {
            if (running_) std::cerr << "Accept failed" << std::endl;
            continue;
        }

        std::thread([this, client_fd]() {
            this->handleClient(client_fd);
        }).detach();
    }
}

void HttpServer::stop() {
    running_ = false;
    if (server_fd_ != -1) {
        CLOSE_SOCKET(server_fd_);
        server_fd_ = -1;
    }
}

void HttpServer::handleClient(int client_fd) {
    char buffer[4096] = {0};
#ifdef _WIN32
    int valread = recv(client_fd, buffer, 4096, 0);
#else
    int valread = read(client_fd, buffer, 4096);
#endif

    if (valread <= 0) {
        CLOSE_SOCKET(client_fd);
        return;
    }

    // Parse Request
    std::string request(buffer);
    std::string method, path;
    std::istringstream stream(request);
    stream >> method >> path;

    // Extract Body
    std::string body;
    size_t body_pos = request.find("\r\n\r\n");
    if (body_pos != std::string::npos) {
        body = request.substr(body_pos + 4);
    }


    // Routing
    if (method == "GET") {
        if (path == "/") path = "/index.html";
        
        if (path == "/api/progress") {
            handleProgress(client_fd);
        } else if (path == "/api/results") {
            handleResults(client_fd);
        } else if (path == "/api/browse") {
            handleBrowse(client_fd);
        } else {

            // Serve static files
            if (path.find(".") != std::string::npos) {
                // Determine content type
                std::string content_type = "text/plain";
                if (path.find(".html") != std::string::npos) content_type = "text/html";
                else if (path.find(".css") != std::string::npos) content_type = "text/css";
                else if (path.find(".js") != std::string::npos) content_type = "application/javascript";
                
                // Adjust path to gui/ directory (relative to build folder)
                std::string file_path = "../gui" + path;
                sendFile(client_fd, file_path, content_type);
            } else {
                sendError(client_fd, 404, "Not Found");
            }
        }
    } else if (method == "POST") {
        if (path == "/api/wipe") {
            handleWipe(client_fd, body);
        } else if (path == "/api/scan") {
            handleScan(client_fd, body);
        } else if (path == "/api/carve") {
            handleCarve(client_fd, body);
        } else if (path == "/api/save-dialog") {
            handleSaveDialog(client_fd, body);
        } else {
            sendError(client_fd, 404, "Not Found");
        }
    } else {
        sendError(client_fd, 405, "Method Not Allowed");
    }
    
    // Do NOT close here if we keep connection alive, but for simple server we close
    // Some browsers need keep-alive, but let's close for simplicity
    // Actually standard is to close unless Keep-Alive header
    // Wait for data to flush?
#ifdef _WIN32
    shutdown(client_fd, SD_SEND);
#endif
    CLOSE_SOCKET(client_fd);
}

void HttpServer::sendResponse(int client_fd, const std::string& headers, const std::string& body) {
    std::string response = "HTTP/1.1 200 OK\r\n" + headers + "\r\n\r\n" + body;
    
#ifdef _WIN32
    send(client_fd, response.c_str(), response.length(), 0);
#else
    write(client_fd, response.c_str(), response.length());
#endif
}

void HttpServer::sendJson(int client_fd, const std::string& json) {
    std::string headers = "Content-Type: application/json\r\nContent-Length: " + std::to_string(json.length());
    sendResponse(client_fd, headers, json);
}

void HttpServer::sendFile(int client_fd, const std::string& filepath, const std::string& content_type) {
    std::ifstream file(filepath, std::ios::binary);
    if (!file) {
        sendError(client_fd, 404, "File Not Found");
        return;
    }
    
    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string body = buffer.str();
    
    std::string headers = "Content-Type: " + content_type + "\r\nContent-Length: " + std::to_string(body.length());
    sendResponse(client_fd, headers, body);
}

void HttpServer::sendError(int client_fd, int code, const std::string& message) {
    std::string body = "{\"error\": \"" + message + "\"}";
    std::string headers = "Content-Type: application/json\r\nContent-Length: " + std::to_string(body.length());
    std::string response = "HTTP/1.1 " + std::to_string(code) + " Error\r\n" + headers + "\r\n\r\n" + body;
    
#ifdef _WIN32
    send(client_fd, response.c_str(), response.length(), 0);
#else
    write(client_fd, response.c_str(), response.length());
#endif
}

// ... API Handlers below remain largely same as they just call backend ...
// I'll include one sample to ensure context is kept 

// Helper to parse JSON (very basic)
std::string getJsonValue(const std::string& json, const std::string& key) {
    size_t key_pos = json.find("\"" + key + "\"");
    if (key_pos == std::string::npos) return "";
    
    size_t val_start = json.find(":", key_pos) + 1;
    size_t val_end = json.find_first_of(",}", val_start);
    
    std::string val = json.substr(val_start, val_end - val_start);
    
    // Trim quotes and whitespace
    val.erase(0, val.find_first_not_of(" \t\n\r\""));
    val.erase(val.find_last_not_of(" \t\n\r\"") + 1);
    
    return val;
}

void HttpServer::handleWipe(int client_fd, const std::string& body) {
    std::string filepath = getJsonValue(body, "filepath");
    std::string methodStr = getJsonValue(body, "method");
    
    if (filepath.empty()) {
        sendError(client_fd, 400, "Missing file path");
        return;
    }
    
    // Parse method from numeric string (0-3) or name
    WipeMethod method = WIPE_DOD5220; // Default
    if (methodStr == "0" || methodStr == "zeros") method = WIPE_ZEROS;
    else if (methodStr == "1" || methodStr == "random") method = WIPE_RANDOM;
    else if (methodStr == "2" || methodStr == "dod") method = WIPE_DOD5220;
    else if (methodStr == "3" || methodStr == "gutmann") method = WIPE_GUTMANN;
    
    // Run synchronously - wipe operation completes before response
    bool success = wipeFile(filepath, method);
    
    if (success) {
        sendJson(client_fd, "{\"status\": \"success\", \"message\": \"File wiped successfully\"}");
    } else {
        sendJson(client_fd, "{\"status\": \"error\", \"error\": \"Wipe operation failed\"}");
    }
}

void HttpServer::handleScan(int client_fd, const std::string& body) {
    std::string device = getJsonValue(body, "devicePath");
    if (device.empty()) {
        device = getJsonValue(body, "device");
    }
    
    if (device.empty()) {
        sendError(client_fd, 400, "Missing device path");
        return;
    }
    
    // Start scan in background thread
    std::thread([device]() {
        scanDisk(device);
    }).detach();
    
    sendJson(client_fd, "{\"status\": \"started\", \"message\": \"Scan started\"}");
}

void HttpServer::handleCarve(int client_fd, const std::string& body) {
    std::string devicePath = getJsonValue(body, "devicePath");
    std::string offsetStr = getJsonValue(body, "offset");
    std::string sizeStr = getJsonValue(body, "size");
    std::string fileType = getJsonValue(body, "type");
    std::string userOutputPath = getJsonValue(body, "outputPath");  // User-specified output path
    
    if (devicePath.empty() || offsetStr.empty() || sizeStr.empty()) {
        sendError(client_fd, 400, "Missing required parameters");
        return;
    }
    
    uint64_t offset = 0;
    uint64_t size = 0;
    try {
        offset = std::stoull(offsetStr);
        size = std::stoull(sizeStr);
    } catch (...) {
        sendError(client_fd, 400, "Invalid offset or size");
        return;
    }
    
    std::string outputPath;
    
    // Use user-specified path if provided, otherwise generate default
    if (!userOutputPath.empty()) {
        outputPath = userOutputPath;
    } else {
        // Generate output filename based on type and offset - preserve original format
        std::string extension = ".bin";
        std::string typeUpper = fileType;
        // Normalize type to uppercase for comparison
        std::transform(typeUpper.begin(), typeUpper.end(), typeUpper.begin(), ::toupper);
        
        if (typeUpper == "JPEG" || typeUpper == "JPG") extension = ".jpg";
        else if (typeUpper == "PNG") extension = ".png";
        else if (typeUpper == "PDF") extension = ".pdf";
        else if (typeUpper == "ZIP") extension = ".zip";
        else if (typeUpper == "ZIP/DOCX" || typeUpper == "DOCX") extension = ".docx";
        else if (typeUpper == "GIF") extension = ".gif";
        else if (typeUpper == "BMP") extension = ".bmp";
        else if (typeUpper == "ELF") extension = ".elf";
        else if (typeUpper == "PE_EXE" || typeUpper == "EXE") extension = ".exe";
        else if (typeUpper == "MP3") extension = ".mp3";
        else if (typeUpper == "MP4") extension = ".mp4";
        else if (typeUpper == "WAV") extension = ".wav";
        else if (typeUpper == "7Z") extension = ".7z";
        else if (typeUpper == "RAR") extension = ".rar";
        
        // Cross-platform output path
#ifdef _WIN32
        outputPath = "recovered_" + std::to_string(offset) + extension;
#else
        outputPath = "/tmp/recovered_" + std::to_string(offset) + extension;
#endif
    }
    
    bool success = carveFile(devicePath, offset, size, outputPath);
    
    // Escape output path for JSON response
    std::string escaped_path;
    for (char c : outputPath) {
        if (c == '\\') escaped_path += "\\\\";
        else if (c == '"') escaped_path += "\\\"";
        else escaped_path += c;
    }
    
    if (success) {
        sendJson(client_fd, "{\"status\": \"success\", \"message\": \"File saved to " + escaped_path + "\", \"path\": \"" + escaped_path + "\"}");
    } else {
        sendJson(client_fd, "{\"status\": \"error\", \"error\": \"Failed to carve file\"}");
    }
}

void HttpServer::handleProgress(int client_fd) {
    float progress = scan_progress.load();
    bool complete = g_scan_complete.load();
    
    // Get count of files found so far
    size_t filesFound = 0;
    {
        std::lock_guard<std::mutex> lock(g_results_mutex);
        filesFound = g_scan_results.size();
    }
    
    std::string json = "{\"progress\": " + std::to_string(progress * 100.0f) + 
                       ", \"complete\": " + (complete ? "true" : "false") + 
                       ", \"filesFound\": " + std::to_string(filesFound) + "}";
    sendJson(client_fd, json);
}

void HttpServer::handleResults(int client_fd) {
    bool complete = g_scan_complete.load();
    float progress = scan_progress.load();
    
    std::string json = "{\"complete\": " + std::string(complete ? "true" : "false") + 
                       ", \"progress\": " + std::to_string(progress * 100.0f) + 
                       ", \"files\": [";
    
    {
        std::lock_guard<std::mutex> lock(g_results_mutex);
        bool first = true;
        for (const auto& file : g_scan_results) {
            if (!first) json += ",";
            first = false;
            
            json += "{\"offset\": " + std::to_string(file.offset) + 
                    ", \"size\": " + std::to_string(file.size) + 
                    ", \"type\": \"" + file.type_name + "\"}";
        }
    }
    
    json += "], \"devicePath\": \"";
    
    // Escape device path
    {
        std::lock_guard<std::mutex> lock(g_results_mutex);
        for (char c : g_current_device_path) {
            if (c == '\\') json += "\\\\";
            else if (c == '"') json += "\\\"";
            else json += c;
        }
    }
    
    json += "\"}";
    sendJson(client_fd, json);
}


void HttpServer::handleBrowse(int client_fd) {
    std::string path = openFileDialog("Select File to Wipe");
    // Escape backslashes for JSON
    std::string escaped_path;
    for (char c : path) {
        if (c == '\\') escaped_path += "\\\\";
        else escaped_path += c;
    }
    std::string json = "{\"path\": \"" + escaped_path + "\"}";
    sendJson(client_fd, json);
}

void HttpServer::handleSaveDialog(int client_fd, const std::string& body) {
    std::string fileType = getJsonValue(body, "type");
    std::string offsetStr = getJsonValue(body, "offset");
    
    // Determine default filename and filter based on file type
    std::string extension = ".bin";
    std::string filterDesc = "Binary Files";
    std::string filterExt = "*.bin";
    std::string typeUpper = fileType;
    std::transform(typeUpper.begin(), typeUpper.end(), typeUpper.begin(), ::toupper);
    
    if (typeUpper == "JPEG" || typeUpper == "JPG") {
        extension = ".jpg";
        filterDesc = "JPEG Images";
        filterExt = "*.jpg";
    } else if (typeUpper == "PNG") {
        extension = ".png";
        filterDesc = "PNG Images";
        filterExt = "*.png";
    } else if (typeUpper == "PDF") {
        extension = ".pdf";
        filterDesc = "PDF Documents";
        filterExt = "*.pdf";
    } else if (typeUpper == "ZIP") {
        extension = ".zip";
        filterDesc = "ZIP Archives";
        filterExt = "*.zip";
    } else if (typeUpper == "ZIP/DOCX" || typeUpper == "DOCX") {
        extension = ".docx";
        filterDesc = "Word Documents";
        filterExt = "*.docx";
    } else if (typeUpper == "GIF") {
        extension = ".gif";
        filterDesc = "GIF Images";
        filterExt = "*.gif";
    } else if (typeUpper == "BMP") {
        extension = ".bmp";
        filterDesc = "BMP Images";
        filterExt = "*.bmp";
    } else if (typeUpper == "ELF") {
        extension = ".elf";
        filterDesc = "ELF Executables";
        filterExt = "*.elf";
    } else if (typeUpper == "PE_EXE" || typeUpper == "EXE") {
        extension = ".exe";
        filterDesc = "Windows Executables";
        filterExt = "*.exe";
    } else if (typeUpper == "MP3") {
        extension = ".mp3";
        filterDesc = "MP3 Audio";
        filterExt = "*.mp3";
    } else if (typeUpper == "MP4") {
        extension = ".mp4";
        filterDesc = "MP4 Video";
        filterExt = "*.mp4";
    } else if (typeUpper == "WAV") {
        extension = ".wav";
        filterDesc = "WAV Audio";
        filterExt = "*.wav";
    } else if (typeUpper == "7Z") {
        extension = ".7z";
        filterDesc = "7-Zip Archives";
        filterExt = "*.7z";
    } else if (typeUpper == "RAR") {
        extension = ".rar";
        filterDesc = "RAR Archives";
        filterExt = "*.rar";
    }
    
    std::string defaultFilename = "recovered_" + offsetStr + extension;
    std::string dialogTitle = "Save Recovered " + typeUpper + " File";
    
    std::string path = saveFileDialog(dialogTitle, defaultFilename, filterDesc, filterExt);
    
    // Escape backslashes for JSON
    std::string escaped_path;
    for (char c : path) {
        if (c == '\\') escaped_path += "\\\\";
        else escaped_path += c;
    }
    std::string json = "{\"path\": \"" + escaped_path + "\"}";
    sendJson(client_fd, json);
}

// === Utilities ===

// Very basic JSON parser looking for "key": "value" or "key": number
std::string HttpServer::parseJsonString(const std::string& json, const std::string& key) {
    std::string keyPattern = "\"" + key + "\":";
    size_t pos = json.find(keyPattern);
    if (pos == std::string::npos) return "";
    
    pos += keyPattern.length();
    
    // Skip whitespace
    while (pos < json.length() && (json[pos] == ' ' || json[pos] == '\t' || json[pos] == '\n')) pos++;
    
    if (pos >= json.length()) return "";
    
    if (json[pos] == '"') {
        // String value
        pos++; // Skip opening quote
        size_t end = json.find("\"", pos);
        if (end == std::string::npos) return "";
        return json.substr(pos, end - pos);
    } else {
        // Numeric value (for offset/size treated as string)
        size_t end = pos;
        while (end < json.length() && (isdigit(json[end]) || json[end] == '.')) end++;
        return json.substr(pos, end - pos);
    }
}

int HttpServer::parseInt(const std::string& json, const std::string& key) {
    std::string val = parseJsonString(json, key);
    if (val.empty()) return 0;
    try {
        return std::stoi(val);
    } catch (...) {
        return 0;
    }
}

// End of server.cpp
