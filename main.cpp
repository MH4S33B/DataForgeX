#include <iostream>
#include <string>
#include <thread>
#include <chrono>
#include "backend/backend.h"
#include "backend/server.h"
#include "DataForgeX.h"

using namespace std;
using namespace DataForgeX;

// Helper to open browser
void openBrowser(const string& url) {
    string cmd;
#ifdef _WIN32
    cmd = "start " + url;
#elif __APPLE__
    cmd = "open " + url;
#else
    cmd = "xdg-open " + url;
#endif
    system(cmd.c_str());
}

int main(int argc, char** argv) {
    // Parse command-line arguments for log path
    string log_path = "/tmp/dataforgeX.log";  // Default
    if (argc > 1) {
        for (int i = 1; i < argc; i++) {
            string arg = argv[i];
            if (arg == "--log-path" && i + 1 < argc) {
                log_path = argv[i + 1];
                break;
            } else if (arg.find("--log-path=") == 0) {
                log_path = arg.substr(11);
                break;
            }
        }
    }
    
    if (!initializeLogging(log_path)) {
        cerr << "Warning: Could not initialize logging at " << log_path << endl;
    }
    
    logMessage("INFO", "DataForgeX application started");
    logMessage("INFO", "Log file: " + log_path);
    logMessage("INFO", "Switching to Web GUI mode");

    // Initialize backend logic
    initializeBackend("/tmp");

    // Start HTTP Server
    HttpServer server(8080);
    
    // Launch browser in a separate thread after a short delay to ensure server is ready
    std::thread browserThread([](){
        std::this_thread::sleep_for(std::chrono::seconds(1));
        std::cout << "Opening browser..." << std::endl;
        openBrowser("http://localhost:8080");
    });
    browserThread.detach();
    
    std::cout << "============================================" << std::endl;
    std::cout << "   DataForgeX Web Server Running            " << std::endl;
    std::cout << "   Access at: http://localhost:8080         " << std::endl;
    std::cout << "   Press Ctrl+C to stop                     " << std::endl;
    std::cout << "============================================" << std::endl;

    // Blocking call to start server
    server.start();

    // Cleanup
    logMessage("INFO", "Shutting down DataForgeX");
    shutdownBackend();
    
    return 0;
}
