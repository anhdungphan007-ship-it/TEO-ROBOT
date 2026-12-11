# TÈO Xiaozhi VN v1.2.0 – Memory, Motor & Audio Stability

USB-only prerelease from 1.1.9, ESP-IDF 5.5.1. Fix the decoded media divide-by-zero path, isolate media playback from conversation, remove one blocking AFE downstream path and add RAM snapshots. Motor default 500 Hz, bounded Serial duration up to 10 seconds, 40% duty cap. Bootloader, partition table, GPIO and Wi-Fi provisioning are retained. Hardware verification is pending. See ROOT-CAUSE-REPORT.md, MEMORY-AUDIT.md and HARDWARE-TEST-GUIDE.md.
