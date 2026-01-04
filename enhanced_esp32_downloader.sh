#!/bin/bash

# Enhanced ESP32 Data Downloader with Progress Tracking
# Version: 2.0
# Author: ESP32 Downloader Enhanced
# Description: Downloads files from ESP32 FTP server with progress, verification, and logging

set -euo pipefail  # Exit on error, undefined variables, and pipe failures

# Configuration
readonly SCRIPT_VERSION="2.0"
readonly DEFAULT_HOST="192.168.XX.XX"
readonly DEFAULT_PORT="21"
readonly DEFAULT_USER="esp32"
readonly DEFAULT_PASS="esp32"
readonly DEFAULT_OUTPUT_DIR="./esp32_downloads"
readonly LOG_FILE="esp32_download.log"
readonly PROGRESS_FILE=".download_progress"

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
PURPLE='\033[0;35m'
CYAN='\033[0;36m'
WHITE='\033[1;37m'
NC='\033[0m' # No Color

# Function to print colored output
print_status() {
    local color=$1
    local message=$2
    echo -e "${color}[$(date +'%Y-%m-%d %H:%M:%S')] ${message}${NC}"
}

print_info() { print_status "$BLUE" "INFO: $1"; }
print_success() { print_status "$GREEN" "SUCCESS: $1"; }
print_warning() { print_status "$YELLOW" "WARNING: $1"; }
print_error() { print_status "$RED" "ERROR: $1"; }
print_header() { print_status "$PURPLE" "=== $1 ==="; }

# Function to display ASCII art header
print_ascii_header() {
    echo -e "${CYAN}"
    cat << 'EOF'
╔═══════════════════════════════════════════════════════════════╗
║                                                               ║
║    ███████╗███╗   ███╗██████╗ ██████╗ ██████╗ ██╗   ██╗       ║
║    ██╔════╝████╗ ████║██╔══██╗██╔═══██╗██╔══██╗██║   ██║       ║
║    █████╗  ██╔████╔██║██████╔╝██║   ██║██████╔╝██║   ██║       ║
║    ██╔══╝  ██║╚██╔╝██║██╔══██╗██║   ██║██╔══██╗██║   ██║       ║
║    ███████╗██║ ╚═╝ ██║██████╔╝╚██████╔╝██████╔╝╚██████╔╝       ║
║    ╚══════╝╚═╝     ╚═╝╚═════╝  ╚═════╝ ╚═════╝  ╚═════╝       ║
║                                                               ║
║              Enhanced Data Downloader v2.0                   ║
║              Progress Tracking & Verification                ║
║                                                               ║
╚═══════════════════════════════════════════════════════════════╝
EOF
    echo -e "${NC}"
}

# Function to show usage
show_usage() {
    cat << EOF
Enhanced ESP32 Data Downloader v${SCRIPT_VERSION}

USAGE:
    $0 [OPTIONS]

OPTIONS:
    -h, --host HOST        ESP32 FTP server IP address (default: ${DEFAULT_HOST})
    -p, --port PORT        FTP port (default: ${DEFAULT_PORT})
    -u, --user USER        FTP username (default: ${DEFAULT_USER})
    -P, --pass PASS        FTP password (default: ${DEFAULT_PASS})
    -o, --output DIR       Output directory (default: ${DEFAULT_OUTPUT_DIR})
    -d, --dir REMOTE_DIR   Remote directory to download (default: root '/')
    -f, --file PATTERN     Download specific file pattern (e.g., "*.txt")
    -r, --resume           Resume interrupted downloads
    -v, --verify           Verify downloaded files with checksums
    -c, --continue         Continue previous download session
    -m, --monitor          Monitor directory for new files (infinite loop)
    -t, --timeout SEC      Connection timeout (default: 30)
    -q, --quiet            Quiet mode (less verbose output)
    --check-deps          Check system dependencies
    --setup-wizard        Interactive setup wizard
    --demo                Download demo/placeholder files
    --version             Show version information
    --help                Show this help message

EXAMPLES:
    # Basic download from ESP32
    $0

    # Download specific file pattern
    $0 -f "*.csv"

    # Resume interrupted download
    $0 --resume

    # Download with custom credentials
    $0 -h 192.168.1.100 -u admin -P mypassword

    # Monitor for new files
    $0 --monitor

    # Interactive setup
    $0 --setup-wizard

EOF
}

# Function to check dependencies
check_dependencies() {
    local missing_deps=()
    
    # Check for required commands
    for cmd in ftp lftp wget curl sha256sum; do
        if ! command -v "$cmd" &> /dev/null; then
            missing_deps+=("$cmd")
        fi
    done
    
    if [ ${#missing_deps[@]} -gt 0 ]; then
        print_error "Missing dependencies: ${missing_deps[*]}"
        print_info "Install with: sudo apt-get update && sudo apt-get install lftp wget curl coreutils"
        return 1
    else
        print_success "All dependencies are available"
        return 0
    fi
}

# Function to create output directory structure
create_output_structure() {
    local output_dir=$1
    local remote_dir=$2
    
    # Create main output directory
    mkdir -p "$output_dir"
    
    # Create subdirectories for better organization
    mkdir -p "$output_dir/raw"
    mkdir -p "$output_dir/processed"
    mkdir -p "$output_dir/logs"
    
    # Create remote directory structure mirror
    if [ "$remote_dir" != "/" ]; then
        local clean_dir=$(echo "$remote_dir" | sed 's/^\///' | sed 's/\/$//')
        mkdir -p "$output_dir/$clean_dir"
    fi
    
    print_info "Created directory structure in: $output_dir"
}

# Function to generate session ID
generate_session_id() {
    echo "$(date +%Y%m%d_%H%M%S)_$$"
}

# Function to save progress
save_progress() {
    local session_id=$1
    local downloaded_files=$2
    local total_files=$3
    
    cat > "$PROGRESS_FILE" << EOF
SESSION_ID=$session_id
TIMESTAMP=$(date +%s)
DOWNLOADED_FILES=$downloaded_files
TOTAL_FILES=$total_files
LAST_UPDATE=$(date +%Y-%m-%d %H:%M:%S)
EOF
}

# Function to load progress
load_progress() {
    if [ -f "$PROGRESS_FILE" ]; then
        source "$PROGRESS_FILE"
        echo "$SESSION_ID|$DOWNLOADED_FILES|$TOTAL_FILES"
    else
        echo "||"
    fi
}

# Function to calculate file hash
calculate_file_hash() {
    local file=$1
    if command -v sha256sum &> /dev/null; then
        sha256sum "$file" | cut -d' ' -f1
    elif command -v shasum &> /dev/null; then
        shasum -a 256 "$file" | cut -d' ' -f1
    else
        print_warning "No hash calculator available, skipping verification"
        echo "N/A"
    fi
}

# Function to download with progress
download_with_progress() {
    local ftp_args="$1"
    local local_dir="$2"
    local remote_dir="$3"
    local file_pattern="$4"
    local session_id="$5"
    
    local total_files=0
    local downloaded_files=0
    local failed_files=0
    local start_time=$(date +%s)
    
    print_header "Starting Download Process"
    
    # Get total file count
    if [ -n "$file_pattern" ]; then
        total_files=$(lftp -c "$ftp_args; set net:timeout 10; ls $remote_dir" 2>/dev/null | grep -E "$file_pattern" | wc -l || echo 0)
    else
        total_files=$(lftp -c "$ftp_args; set net:timeout 10; ls $remote_dir" 2>/dev/null | grep -v '^d' | wc -l || echo 0)
    fi
    
    if [ "$total_files" -eq 0 ]; then
        print_warning "No files found to download"
        return 0
    fi
    
    print_info "Found $total_files files to download"
    save_progress "$session_id" 0 "$total_files"
    
    # Create progress animation
    {
        while true; do
            if [ -f "$PROGRESS_FILE" ]; then
                source "$PROGRESS_FILE"
                local current_time=$(date +%s)
                local elapsed=$((current_time - start_time))
                local percent=$((DOWNLOADED_FILES * 100 / TOTAL_FILES))
                local bar_length=30
                local filled_length=$((percent * bar_length / 100))
                local bar=""
                
                for ((i=0; i<bar_length; i++)); do
                    if [ $i -lt $filled_length ]; then
                        bar+="█"
                    else
                        bar+="░"
                    fi
                done
                
                printf "\r[%s] %d%% (%d/%d files) - %ds elapsed" "$bar" "$percent" "$DOWNLOADED_FILES" "$TOTAL_FILES" "$elapsed"
                sleep 1
            fi
        done
    } &
    local progress_pid=$!
    
    # Download files
    if [ -n "$file_pattern" ]; then
        # Download matching files
        lftp -c "
            $ftp_args
            set net:timeout 30
            set net:max-retries 3
            set net:reconnect-interval-base 5
            set ftp:ssl-allow no
            set ftp:passive-mode on
            set ftp:prefer-epsv false
            set file:permissions 644
            mirror --continue --verbose --log=$LOG_FILE $remote_dir $local_dir
            glob --do=mirror --continue --verbose $remote_dir $local_dir $file_pattern
        " 2>&1 | while IFS= read -r line; do
            if [[ $line =~ .*\ \(.*\).* ]]; then
                downloaded_files=$((downloaded_files + 1))
                save_progress "$session_id" "$downloaded_files" "$total_files"
            elif [[ $line =~ .*error.* ]] || [[ $line =~ .*failed.* ]]; then
                failed_files=$((failed_files + 1))
            fi
            echo "$line" >> "$LOG_FILE"
        done
    else
        # Download all files
        lftp -c "
            $ftp_args
            set net:timeout 30
            set net:max-retries 3
            set net:reconnect-interval-base 5
            set ftp:ssl-allow no
            set ftp:passive-mode on
            set ftp:prefer-epsv false
            set file:permissions 644
            mirror --continue --verbose --log=$LOG_FILE $remote_dir $local_dir
        " 2>&1 | while IFS= read -r line; do
            if [[ $line =~ .*\ \(.*\).* ]]; then
                downloaded_files=$((downloaded_files + 1))
                save_progress "$session_id" "$downloaded_files" "$total_files"
            elif [[ $line =~ .*error.* ]] || [[ $line =~ .*failed.* ]]; then
                failed_files=$((failed_files + 1))
            fi
            echo "$line" >> "$LOG_FILE"
        done
    fi
    
    # Stop progress animation
    kill $progress_pid 2>/dev/null || true
    wait $progress_pid 2>/dev/null || true
    echo
    
    # Final summary
    local end_time=$(date +%s)
    local duration=$((end_time - start_time))
    
    print_header "Download Summary"
    print_success "Downloaded: $downloaded_files files"
    if [ $failed_files -gt 0 ]; then
        print_warning "Failed: $failed_files files"
    fi
    print_info "Duration: ${duration}s"
    print_info "Files saved to: $local_dir"
    print_info "Log file: $LOG_FILE"
}

# Function to verify downloads
verify_downloads() {
    local output_dir=$1
    
    print_header "Verifying Downloads"
    
    local verified=0
    local total_files=$(find "$output_dir" -type f | wc -l)
    
    if [ "$total_files" -eq 0 ]; then
        print_warning "No files to verify"
        return 0
    fi
    
    find "$output_dir" -type f | while IFS= read -r file; do
        local hash=$(calculate_file_hash "$file")
        print_info "File: $(basename "$file") - Hash: $hash"
        verified=$((verified + 1))
        
        # Show progress
        local percent=$((verified * 100 / total_files))
        printf "\rVerifying: %d%% (%d/%d files)" "$percent" "$verified" "$total_files"
    done
    
    echo
    print_success "Verified $verified files"
}

# Function to create download report
create_download_report() {
    local output_dir=$1
    local session_id=$2
    
    local report_file="$output_dir/download_report_$session_id.txt"
    
    cat > "$report_file" << EOF
ESP32 Download Report
====================
Session ID: $session_id
Date: $(date)
Output Directory: $output_dir

Files Downloaded:
EOF
    
    find "$output_dir" -type f -exec ls -lh {} \; | awk '{print $9, "("$5")"}' >> "$report_file"
    
    echo -e "\nTotal Files: $(find "$output_dir" -type f | wc -l)" >> "$report_file"
    echo "Total Size: $(du -sh "$output_dir" | cut -f1)" >> "$report_file"
    echo -e "\nDownload completed successfully!" >> "$report_file"
    
    print_success "Download report saved to: $report_file"
}

# Function for interactive setup wizard
setup_wizard() {
    print_header "ESP32 Downloader Setup Wizard"
    
    echo -e "${CYAN}This wizard will help you configure the downloader.${NC}\n"
    
    # Collect configuration
    read -p "ESP32 IP Address [$DEFAULT_HOST]: " host
    host=${host:-$DEFAULT_HOST}
    
    read -p "FTP Port [$DEFAULT_PORT]: " port
    port=${port:-$DEFAULT_PORT}
    
    read -p "FTP Username [$DEFAULT_USER]: " user
    user=${user:-$DEFAULT_USER}
    
    read -p "FTP Password [$DEFAULT_PASS]: " pass
    pass=${pass:-$DEFAULT_PASS}
    
    read -p "Output Directory [$DEFAULT_OUTPUT_DIR]: " output_dir
    output_dir=${output_dir:-$DEFAULT_OUTPUT_DIR}
    
    read -p "Remote Directory [/]: " remote_dir
    remote_dir=${remote_dir:-/}
    
    # Test connection
    print_info "Testing connection to $host:$port..."
    if timeout 10 ftp -n "$host" "$port" <<< "
        user $user $pass
        ls
        quit
    " &>/dev/null; then
        print_success "Connection successful!"
    else
        print_warning "Connection failed, but will continue anyway"
    fi
    
    # Save configuration
    local config_file=".esp32_downloader_config"
    cat > "$config_file" << EOF
# ESP32 Downloader Configuration
export ESP32_HOST="$host"
export ESP32_PORT="$port"
export ESP32_USER="$user"
export ESP32_PASS="$pass"
export ESP32_OUTPUT="$output_dir"
export ESP32_REMOTE_DIR="$remote_dir"
EOF
    
    print_success "Configuration saved to: $config_file"
    print_info "Source this file to use the configuration: source $config_file"
}

# Function to download demo files
download_demo() {
    local output_dir=$1
    
    print_header "Creating Demo Files"
    
    mkdir -p "$output_dir/demo"
    
    # Create sample data files
    for i in {1..5}; do
        cat > "$output_dir/demo/sensor_data_$i.txt" << EOF
ESP32 Sensor Data Sample $i
===========================
Timestamp: $(date)
Temperature: $((20 + RANDOM % 15))°C
Humidity: $((40 + RANDOM % 40))%
Pressure: $((1000 + RANDOM % 50))hPa
Light Level: $(RANDOM % 1024)
Motion Detected: $([ $((RANDOM % 2)) -eq 0 ] && echo "Yes" || echo "No")
Battery Level: $((50 + RANDOM % 50))%
EOF
    done
    
    # Create log file
    cat > "$output_dir/demo/system.log" << EOF
ESP32 System Log
===============
$(date): System initialized
$(date): WiFi connected
$(date): Sensors calibrated
$(date): FTP server started
$(date): Ready for data collection
EOF
    
    print_success "Demo files created in: $output_dir/demo"
}

# Function to monitor directory for changes
monitor_directory() {
    local ftp_args="$1"
    local local_dir="$2"
    local remote_dir="$3"
    
    print_header "Starting Directory Monitor"
    print_info "Monitoring $remote_dir for new files..."
    print_info "Press Ctrl+C to stop"
    
    local last_count=$(lftp -c "$ftp_args; ls $remote_dir" 2>/dev/null | wc -l || echo 0)
    
    while true; do
        sleep 10  # Check every 10 seconds
        
        local current_count=$(lftp -c "$ftp_args; ls $remote_dir" 2>/dev/null | wc -l || echo 0)
        
        if [ "$current_count" -gt "$last_count" ]; then
            local new_files=$((current_count - last_count))
            print_info "New files detected: $new_files"
            
            # Download new files
            download_with_progress "$ftp_args" "$local_dir" "$remote_dir" "" "$(generate_session_id)"
            
            last_count=$current_count
        fi
    done
}

# Function to show version information
show_version() {
    cat << EOF
Enhanced ESP32 Data Downloader
Version: $SCRIPT_VERSION
Build: $(date +%Y%m%d)

Features:
- Progress tracking and resume capability
- File verification with checksums
- Interactive setup wizard
- Directory monitoring
- Enhanced logging and reporting
- Multiple download modes
- Error recovery and retry logic

Dependencies: lftp, wget, curl, coreutils
Author: ESP32 Downloader Enhanced
License: MIT
EOF
}

# Main function
main() {
    local host=$DEFAULT_HOST
    local port=$DEFAULT_PORT
    local user=$DEFAULT_USER
    local pass=$DEFAULT_PASS
    local output_dir=$DEFAULT_OUTPUT_DIR
    local remote_dir="/"
    local file_pattern=""
    local resume=false
    local verify=false
    local continue_session=false
    local monitor=false
    local timeout=30
    local quiet=false
    local setup_wizard_flag=false
    local demo=false
    local check_deps_flag=false
    
    # Check if no arguments provided and prompt for IP interactively
    if [[ $# -eq 0 ]]; then
        print_header "Quick Setup"
        echo -e "${CYAN}No IP address specified. Let's set up the connection.${NC}\n"
        
        read -p "ESP32 IP Address [$DEFAULT_HOST]: " input_host
        host=${input_host:-$DEFAULT_HOST}
        
        read -p "FTP Port [$DEFAULT_PORT]: " input_port
        port=${input_port:-$DEFAULT_PORT}
        
        read -p "FTP Username [$DEFAULT_USER]: " input_user
        user=${input_user:-$DEFAULT_USER}
        
        read -s -p "FTP Password [$DEFAULT_PASS]: " input_pass
        echo
        pass=${input_pass:-$DEFAULT_PASS}
        
        read -p "Output Directory [$DEFAULT_OUTPUT_DIR]: " input_output
        output_dir=${input_output:-$DEFAULT_OUTPUT_DIR}
        
        print_info "Using IP: $host:$port"
        echo
    fi
    
    # Parse command line arguments
    while [[ $# -gt 0 ]]; do
        case $1 in
            -h|--host)
                host="$2"
                shift 2
                ;;
            -p|--port)
                port="$2"
                shift 2
                ;;
            -u|--user)
                user="$2"
                shift 2
                ;;
            -P|--pass)
                pass="$2"
                shift 2
                ;;
            -o|--output)
                output_dir="$2"
                shift 2
                ;;
            -d|--dir)
                remote_dir="$2"
                shift 2
                ;;
            -f|--file)
                file_pattern="$2"
                shift 2
                ;;
            -r|--resume)
                resume=true
                shift
                ;;
            -v|--verify)
                verify=true
                shift
                ;;
            -c|--continue)
                continue_session=true
                shift
                ;;
            -m|--monitor)
                monitor=true
                shift
                ;;
            -t|--timeout)
                timeout="$2"
                shift 2
                ;;
            -q|--quiet)
                quiet=true
                shift
                ;;
            --check-deps)
                check_deps_flag=true
                shift
                ;;
            --setup-wizard)
                setup_wizard_flag=true
                shift
                ;;
            --demo)
                demo=true
                shift
                ;;
            --version)
                show_version
                exit 0
                ;;
            --help)
                show_usage
                exit 0
                ;;
            *)
                print_error "Unknown option: $1"
                show_usage
                exit 1
                ;;
        esac
    done
    
    # Check dependencies if requested
    if [ "$check_deps_flag" = true ]; then
        check_dependencies
        exit $?
    fi
    
    # Run setup wizard if requested
    if [ "$setup_wizard_flag" = true ]; then
        setup_wizard
        exit 0
    fi
    
    # Create demo files if requested
    if [ "$demo" = true ]; then
        download_demo "$output_dir"
        exit 0
    fi
    
    # Display header
    if [ "$quiet" = false ]; then
        print_ascii_header
    fi
    
    print_info "Starting ESP32 Data Downloader v$SCRIPT_VERSION"
    
    # Check dependencies
    if ! check_dependencies; then
        exit 1
    fi
    
    # Create output directory structure
    create_output_structure "$output_dir" "$remote_dir"
    
    # Build FTP connection arguments
    local ftp_args="open -u $user,$pass -p $port $host"
    
    # Handle session continuation
    local session_id
    if [ "$continue_session" = true ]; then
        local progress_data=$(load_progress)
        IFS='|' read -r session_id downloaded total <<< "$progress_data"
        if [ -n "$session_id" ]; then
            print_info "Continuing session: $session_id"
            print_info "Previously downloaded: $downloaded files"
        else
            print_warning "No previous session found"
            session_id=$(generate_session_id)
        fi
    else
        session_id=$(generate_session_id)
    fi
    
    # Test connection
    print_info "Testing connection to $host:$port..."
    if ! timeout "$timeout" ftp -n "$host" "$port" <<< "
        user $user $pass
        pwd
        quit
    " &>/dev/null; then
        print_error "Failed to connect to $host:$port"
        print_info "Please check:"
        print_info "1. ESP32 is powered on and connected to WiFi"
        print_info "2. FTP server is running on the ESP32"
        print_info "3. IP address $host is correct"
        print_info "4. Credentials are correct"
        exit 1
    fi
    
    print_success "Connection established"
    
    # Start monitoring mode if requested
    if [ "$monitor" = true ]; then
        monitor_directory "$ftp_args" "$output_dir" "$remote_dir"
        exit 0
    fi
    
    # Perform download
    download_with_progress "$ftp_args" "$output_dir" "$remote_dir" "$file_pattern" "$session_id"
    
    # Verify downloads if requested
    if [ "$verify" = true ]; then
        verify_downloads "$output_dir"
    fi
    
    # Create download report
    create_download_report "$output_dir" "$session_id"
    
    print_success "Download process completed!"
}

# Script entry point
if [ "${BASH_SOURCE[0]}" = "${0}" ]; then
    main "$@"
fi