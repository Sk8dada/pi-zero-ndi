# rpicam-ndi

A lightweight NDI (Network Device Interface) bridge for Raspberry Pi cameras using the modern rpicam/libcamera tools. This project enables your Raspberry Pi to stream camera video over the network as an NDI source, compatible with professional video production software.

## Features

- **Uncompressed YUV420 Streaming**: Sends raw I420 format to NDI for optimal compatibility
- **NDI SDK v6 Compatible**: Works with the latest NDI SDK
- **Modern Camera Stack**: Uses rpicam-vid/libcamera (compatible with current Raspberry Pi OS)
- **Optimized for Pi Zero 2 W**: Efficient resource usage on limited hardware
- **Configurable**: Easy configuration via INI file
- **Systemd Service**: Auto-start on boot
- **Clean Shutdown**: Graceful handling of signals

## Hardware Requirements

- Raspberry Pi Zero 2 W (or any Raspberry Pi with camera support)
- Raspberry Pi Camera Module (v1, v2, v3, or HQ)
- Network connection (WiFi or Ethernet)

## Software Requirements

- Raspberry Pi OS (Bullseye or later)
- libcamera/rpicam-tools
- NDI SDK v6 for embedded Linux (ARM)

## Installation

### 1. Install Dependencies

```bash
# Update system
sudo apt update && sudo apt upgrade -y

# Install build tools and libcamera
sudo apt install -y build-essential cmake pkg-config git
sudo apt install -y libcamera-dev libcamera-tools rpicam-apps

# Install development libraries
sudo apt install -y libavcodec-dev libavformat-dev libavutil-dev
```

### 2. Install NDI SDK v6

Download the NDI SDK v6 for Linux ARM from Vizrt:
- Visit: https://ndi.video/for-developers/ndi-sdk/
- Download the "NDI SDK for Linux" (ARM version)
- Run the installer script which will download the SDK

```bash
# Run the installer (adjust filename as needed)
sh Install_NDI_SDK_Linux.sh

# This creates a "NDI SDK for Linux" folder with include/ and lib/ subdirectories
# Copy the files to system locations:

# Copy headers
sudo cp -r "NDI SDK for Linux/include/"* /usr/local/include/

# Copy libraries (for Raspberry Pi, use aarch64-rpi4-linux-gnueabi)
sudo cp "NDI SDK for Linux/lib/"* /usr/local/lib/

# Update library cache
sudo ldconfig

# Verify installation
ls /usr/local/include/Processing.NDI.Lib.h
ls /usr/local/lib/libndi.so*
```

### 3. Build rpicam-ndi

```bash
# Clone or copy this project
cd ~/
git clone <your-repo-url> rpicam-ndi
cd rpicam-ndi

# Create build directory
mkdir build
cd build

# Configure with CMake
cmake ..

# Build
make -j4

# Install
sudo make install
```

### 4. Configure

```bash
# Create config directory
sudo mkdir -p /etc/rpicam-ndi

# Copy example config
sudo cp ../config.ini.example /etc/rpicam-ndi/config.ini

# Edit configuration
sudo nano /etc/rpicam-ndi/config.ini
```

### 5. Set Up Systemd Service (Optional)

To have the NDI stream start automatically on boot:

Be carful! If your Raspberry Pi user isn't "pi", update it in the .service file before copying it.

```bash
# Copy service file
sudo cp ../rpicam-ndi.service /etc/systemd/system/

# Reload systemd
sudo systemctl daemon-reload

# Enable service
sudo systemctl enable rpicam-ndi

# Start service
sudo systemctl start rpicam-ndi

# Check status
sudo systemctl status rpicam-ndi
```

## Configuration

Edit `/etc/rpicam-ndi/config.ini`:

```ini
# NDI Configuration
ndi_name=RpiCam NDI           # Name that appears in NDI sources
ndi_groups=                    # NDI groups (leave empty for default)

# Video Configuration
width=1280                     # Video width
height=720                     # Video height
framerate=30                   # Frames per second

# Note: Video is sent as uncompressed YUV420 (I420) format
# NDI will handle compression for network transmission

# Verbose output
verbose=false                   # Enable detailed logging
```

### Recommended Settings for Pi Zero 2 W

**Note**: Video is sent uncompressed to NDI, which handles network compression internally.

- **720p30**: 1280x720 @ 30fps (recommended, good quality)
- **720p15**: 1280x720 @ 15fps (lower bandwidth if needed)
- **480p30**: 640x480 @ 30fps (lowest bandwidth, lower quality)

## Usage

### Manual Start

```bash
# Run with default config
rpicam-ndi

# Run with custom config
rpicam-ndi -c /path/to/config.ini

# Show help
rpicam-ndi --help
```

### View Logs (when running as service)

```bash
# Follow logs in real-time
sudo journalctl -u rpicam-ndi -f

# View recent logs
sudo journalctl -u rpicam-ndi -n 100
```

### Stop Service

```bash
sudo systemctl stop rpicam-ndi
```

## Finding Your NDI Source

Once running, your Raspberry Pi will appear as an NDI source on your network. You can discover it using:

- **OBS Studio**: Install the NDI plugin, then add "NDI Source" and look for your configured name
- **vMix**: NDI sources appear automatically in the input selection
- **NDI Studio Monitor**: Free tool from NDI to view any NDI source
- **Wirecast, TriCaster**, etc.: All professional NDI-compatible software

## Troubleshooting

### Camera Not Found

```bash
# Test camera with rpicam-hello
rpicam-hello

# Check camera detection
rpicam-hello --list-cameras
```

### NDI Source Not Appearing

1. Verify the service is running: `sudo systemctl status rpicam-ndi`
2. Check firewall settings (NDI uses port 5960-5961)
3. Ensure both devices are on the same network
4. Try setting a specific NDI group in config

### Performance Issues

- Lower resolution (try 640x480 @ 30fps)
- Reduce framerate (try 15fps)
- Check network bandwidth (NDI compresses internally but requires good network)

### Build Errors

```bash
# Verify NDI SDK path in CMakeLists.txt
# The SDK should be at /usr/local/include/ndi

# Check pkg-config can find libcamera
pkg-config --modversion libcamera

# Verify all dependencies are installed
```

## Architecture

```
┌─────────────────┐         ┌──────────────┐         ┌─────────────┐
│  rpicam-vid     │ stdout  │  rpicam-ndi  │   NDI   │  Network    │
│  (YUV420/I420)  │────────>│  (Bridge)    │────────>│  Clients    │
└─────────────────┘         └──────────────┘         └─────────────┘
```

The application:
1. Launches `rpicam-vid` to capture uncompressed YUV420 video
2. Reads raw I420 frames from stdout (fixed size per frame)
3. Wraps frames in NDI format
4. Transmits via NDI protocol to the network (NDI handles compression)

## Performance Notes

The Raspberry Pi Zero 2 W can handle:
- 720p @ 30fps with uncompressed YUV420 (recommended)
- 1080p @ 15fps with careful tuning
- Hardware video processing in rpicam-vid offloads CPU
- NDI handles network compression internally for efficient transmission

## License

MIT License - Feel free to use and modify for your projects.

## Contributing

Contributions welcome! Please submit issues and pull requests on GitHub.

## Acknowledgments

- Vizrt for the NDI SDK v6
- Raspberry Pi Foundation for libcamera and rpicam tools
- Inspired by the original raspindi project (updated for modern Raspberry Pi OS and NDI SDK v6)

## Related Projects

- [raspindi](https://github.com/raspberry-pi-camera/raspindi) - Original project using legacy camera stack
- [OBS Studio](https://obsproject.com/) - Free streaming software with NDI support
- [NDI Tools](https://ndi.video/tools/) - Official NDI utilities

## Support

For issues and questions, please use the GitHub issue tracker.
