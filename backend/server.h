#pragma once

#include <string>
#include <functional>
#include <map>
#include <vector>
#include "backend.h"

namespace DataForgeX {

class HttpServer {
public:
    HttpServer(int port = 8080);
    ~HttpServer();

    void start();
    void stop();
    bool isRunning() const { return running_; }

private:
    int port_;
    bool running_;
    int server_fd_;
    
    void handleClient(int client_fd);
    void sendResponse(int client_fd, const std::string& headers, const std::string& body);
    void sendJson(int client_fd, const std::string& json);
    void sendFile(int client_fd, const std::string& filepath, const std::string& content_type);
    void sendError(int client_fd, int code, const std::string& message);
    
    // API handlers
    void handleWipe(int client_fd, const std::string& body);
    void handleScan(int client_fd, const std::string& body);
    void handleCarve(int client_fd, const std::string& body);
    void handleProgress(int client_fd);
    void handleResults(int client_fd);
    void handleBrowse(int client_fd);
    void handleSaveDialog(int client_fd, const std::string& body);

    
    // Utilities
    std::string getContentType(const std::string& path);
    std::map<std::string, std::string> parseHeaders(const std::string& header_str);
    std::string parseJsonString(const std::string& json, const std::string& key);
    int parseInt(const std::string& json, const std::string& key);
};

} // namespace DataForgeX
