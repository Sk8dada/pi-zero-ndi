#include <iostream>
#include <string>
#include <thread>
#include <chrono>
#include <vector>
#include <cstdlib>
#include <cstring>
#include <csignal>
#include <fstream>
#include <sstream>
#include <unistd.h>
#include <sys/wait.h>
#include <Processing.NDI.Lib.h>

// Configuration structure
struct Config {
    std::string ndi_name = "RpiCam NDI";
    std::string ndi_groups = "";
    int width = 1280;
    int height = 720;
    int framerate = 30;
    bool verbose = false;
};

// Global flag for clean shutdown
volatile bool g_running = true;

void signal_handler(int signal) {
    std::cout << "\nReceived signal " << signal << ", shutting down..." << std::endl;
    g_running = false;
}

// Parse configuration from file
Config parse_config(const std::string& config_file) {
    Config config;
    std::ifstream file(config_file);

    if (!file.is_open()) {
        std::cerr << "Warning: Could not open config file " << config_file << ", using defaults" << std::endl;
        return config;
    }

    std::string line;
    while (std::getline(file, line)) {
        // Skip comments and empty lines
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;

        // Parse key=value
        size_t eq_pos = line.find('=');
        if (eq_pos == std::string::npos) continue;

        std::string key = line.substr(0, eq_pos);
        std::string value = line.substr(eq_pos + 1);

        // Trim whitespace
        key.erase(0, key.find_first_not_of(" \t"));
        key.erase(key.find_last_not_of(" \t") + 1);
        value.erase(0, value.find_first_not_of(" \t"));
        value.erase(value.find_last_not_of(" \t") + 1);

        // Set config values
        if (key == "ndi_name") config.ndi_name = value;
        else if (key == "ndi_groups") config.ndi_groups = value;
        else if (key == "width") config.width = std::stoi(value);
        else if (key == "height") config.height = std::stoi(value);
        else if (key == "framerate") config.framerate = std::stoi(value);
        else if (key == "verbose") config.verbose = (value == "true" || value == "1");
    }

    return config;
}

int main(int argc, char* argv[]) {
    std::cout << "rpicam-ndi - Raspberry Pi Camera to NDI Bridge" << std::endl;
    std::cout << "Version 1.0.0" << std::endl << std::endl;

    // Parse command line arguments
    std::string config_file = "/etc/rpicam-ndi/config.ini";
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-c") == 0 || strcmp(argv[i], "--config") == 0) {
            if (i + 1 < argc) {
                config_file = argv[++i];
            }
        } else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            std::cout << "Usage: " << argv[0] << " [options]" << std::endl;
            std::cout << "Options:" << std::endl;
            std::cout << "  -c, --config <file>  Configuration file path (default: /etc/rpicam-ndi/config.ini)" << std::endl;
            std::cout << "  -h, --help           Show this help message" << std::endl;
            return 0;
        }
    }

    // Load configuration
    Config config = parse_config(config_file);

    if (config.verbose) {
        std::cout << "Configuration:" << std::endl;
        std::cout << "  NDI Name: " << config.ndi_name << std::endl;
        std::cout << "  Resolution: " << config.width << "x" << config.height << std::endl;
        std::cout << "  Framerate: " << config.framerate << " fps" << std::endl;
        std::cout << "  Format: Uncompressed YUV420 (I420)" << std::endl << std::endl;
    }

    // Initialize NDI
    if (!NDIlib_initialize()) {
        std::cerr << "Error: Failed to initialize NDI library" << std::endl;
        return 1;
    }

    std::cout << "NDI library initialized successfully" << std::endl;

    // Create NDI sender
    NDIlib_send_create_t send_create;
    send_create.p_ndi_name = config.ndi_name.c_str();
    send_create.p_groups = config.ndi_groups.empty() ? nullptr : config.ndi_groups.c_str();
    send_create.clock_video = true;
    send_create.clock_audio = false;

    NDIlib_send_instance_t ndi_send = NDIlib_send_create(&send_create);
    if (!ndi_send) {
        std::cerr << "Error: Failed to create NDI sender" << std::endl;
        NDIlib_destroy();
        return 1;
    }

    std::cout << "NDI sender created: " << config.ndi_name << std::endl;

    // Set up signal handlers for clean shutdown
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    // Build rpicam-vid command for uncompressed YUV420 output
    std::ostringstream cmd;
    cmd << "rpicam-vid -t 0 --codec yuv420"
        << " --width " << config.width
        << " --height " << config.height
        << " --framerate " << config.framerate
        << " -o - --flush";

    if (config.verbose) {
        std::cout << "Starting rpicam-vid: " << cmd.str() << std::endl;
    }

    // Open pipe to rpicam-vid
    FILE* rpicam = popen(cmd.str().c_str(), "r");
    if (!rpicam) {
        std::cerr << "Error: Failed to start rpicam-vid" << std::endl;
        NDIlib_send_destroy(ndi_send);
        NDIlib_destroy();
        return 1;
    }

    std::cout << "Camera started, streaming to NDI..." << std::endl;
    std::cout << "Press Ctrl+C to stop" << std::endl << std::endl;

    // Calculate frame size for YUV420/I420 format
    // I420 is planar: Y plane (width*height) + U plane (width*height/4) + V plane (width*height/4)
    const size_t frame_size = config.width * config.height * 3 / 2;
    std::vector<uint8_t> frame_buffer(frame_size);

    // NDI video frame for uncompressed I420
    NDIlib_video_frame_v2_t ndi_video_frame = {0};
    ndi_video_frame.xres = config.width;
    ndi_video_frame.yres = config.height;
    ndi_video_frame.FourCC = NDIlib_FourCC_type_I420;  // YUV420 planar format
    ndi_video_frame.frame_rate_N = config.framerate;
    ndi_video_frame.frame_rate_D = 1;
    ndi_video_frame.picture_aspect_ratio = (float)config.width / (float)config.height;
    ndi_video_frame.frame_format_type = NDIlib_frame_format_type_progressive;
    ndi_video_frame.line_stride_in_bytes = config.width;  // Stride for Y plane

    size_t frame_count = 0;
    auto start_time = std::chrono::steady_clock::now();
    auto last_stats_time = start_time;

    // Main loop - read complete YUV420 frames and send to NDI
    while (g_running) {
        // Read exactly one frame worth of data
        size_t total_read = 0;
        while (total_read < frame_size && g_running) {
            size_t bytes_read = fread(frame_buffer.data() + total_read, 1, frame_size - total_read, rpicam);

            if (bytes_read > 0) {
                total_read += bytes_read;
            } else {
                // Check if rpicam-vid has exited
                if (feof(rpicam)) {
                    std::cerr << "Error: rpicam-vid stream ended unexpectedly" << std::endl;
                    g_running = false;
                    break;
                }
            }
        }

        if (total_read == frame_size) {
            // We have a complete frame, send it to NDI
            ndi_video_frame.p_data = frame_buffer.data();
            ndi_video_frame.timecode = NDIlib_send_timecode_synthesize;

            // Send frame to NDI
            NDIlib_send_send_video_v2(ndi_send, &ndi_video_frame);
            frame_count++;

            // Print stats every second
            if (config.verbose) {
                auto now = std::chrono::steady_clock::now();
                auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - last_stats_time).count();
                if (elapsed >= 1000) {
                    auto total_elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - start_time).count();
                    std::cout << "Frames sent: " << frame_count;
                    if (total_elapsed > 0) {
                        std::cout << " | FPS: " << (frame_count / total_elapsed);
                    }
                    std::cout << std::endl;
                    last_stats_time = now;
                }
            }
        }
    }

    std::cout << "\nCleaning up..." << std::endl;

    // Clean up
    pclose(rpicam);
    NDIlib_send_destroy(ndi_send);
    NDIlib_destroy();

    std::cout << "Total frames sent: " << frame_count << std::endl;
    std::cout << "Shutdown complete" << std::endl;

    return 0;
}
