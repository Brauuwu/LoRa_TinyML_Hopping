#include "gw_utils.h"
#include "config.h"

#include <stdio.h>
#include <sys/time.h>
#include <time.h>
#include <wiringPi.h>
#include <wiringPiSPI.h>

std::atomic<bool> g_running(true);

void sigintHandler(int sig) {
    printf("\n\n[RTOS] Nhận tín hiệu ngắt (Signal %d). Đang thu dọn các Task và đóng file an toàn...\n", sig);
    g_running = false;
}

void getTimeStamp(char* buffer, size_t size) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    struct tm* tm_info = localtime(&tv.tv_sec);
    char timeStr[16];
    strftime(timeStr, sizeof(timeStr), "%H:%M:%S", tm_info);
    snprintf(buffer, size, "%s.%03ld", timeStr, tv.tv_usec / 1000);
}

std::string toAsciiString(const uint8_t* data, size_t len, size_t maxLen) {
    std::string s;
    size_t n = (len < maxLen) ? len : maxLen;
    for (size_t i = 0; i < n; i++) {
        char c = (char)data[i];
        s += (c >= 32 && c <= 126) ? c : '.';
    }
    if (len > maxLen) s += "...";
    return s;
}

std::string toHexString(const uint8_t* data, size_t len, size_t maxLen) {
    std::string s;
    char buf[4];
    size_t n = (len < maxLen) ? len : maxLen;
    for (size_t i = 0; i < n; i++) {
        snprintf(buf, sizeof(buf), "%02X", data[i]);
        if (i > 0) s += ' ';
        s += buf;
    }
    if (len > maxLen) s += " ...";
    return s;
}

bool setRealtimePriority(pthread_t thread, int priority) {
    struct sched_param param;
    param.sched_priority = priority;
    return pthread_setschedparam(thread, SCHED_FIFO, &param) == 0;
}

bool initGatewayRadiosHardware(SX1278_WiringPi& radio1, SX1278_WiringPi& radio2, SX1278_WiringPi& radio3) {
    if (wiringPiSetup() < 0) {
        fprintf(stderr, "[FATAL] Không thể khởi tạo WiringPi!\n");
        return false;
    }

    if (wiringPiSPISetup(SPI_CHANNEL, SPI_SPEED) < 0) {
        fprintf(stderr, "[FATAL] Không thể mở kết nối SPI0 (/dev/spidev0.0)!\n");
        return false;
    }

    SX1278_WiringPi::configureSpiNoCs();

    pinMode(MODULE1_CS_PIN, OUTPUT); digitalWrite(MODULE1_CS_PIN, HIGH);
    pinMode(MODULE2_CS_PIN, OUTPUT); digitalWrite(MODULE2_CS_PIN, HIGH);
    pinMode(MODULE3_CS_PIN, OUTPUT); digitalWrite(MODULE3_CS_PIN, HIGH);

    printf("[INIT] Đang khởi động Module 1 (%.3f MHz)... ", MODULE1_FREQ);
    radio1.begin(); printf("OK\n");

    printf("[INIT] Đang khởi động Module 2 (%.3f MHz)... ", MODULE2_FREQ);
    radio2.begin(); printf("OK\n");

    printf("[INIT] Đang khởi động Module 3 (%.3f MHz)... ", MODULE3_FREQ);
    radio3.begin(); printf("OK\n\n");

    return true;
}
