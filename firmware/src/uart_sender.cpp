#include "uart_protocol.hpp"
#include <cerrno>
#include <cstdio>

#ifndef _WIN32
#include <fcntl.h>
#include <termios.h>
#include <unistd.h>
#endif

#ifdef K230_RT_SMART
#include "drv_fpioa.h"
#include "drv_uart.h"
#endif

namespace chess {

UartSender::~UartSender() {
    close();
}

bool UartSender::open(const std::string& dev_path, int baudrate) {
#ifdef K230_HOST_MOCK
    std::printf("[UART][MOCK] Opened %s @ %d bps\n", dev_path.c_str(), baudrate);
    fd_ = 1;
    return true;
#elif defined(_WIN32)
    (void)dev_path;
    (void)baudrate;
    return false;
#else
    fd_ = ::open(dev_path.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (fd_ < 0) {
        std::fprintf(stderr, "[UART] Failed to open %s\n", dev_path.c_str());
        return false;
    }

#ifdef K230_RT_SMART
    if (dev_path == "/dev/uart2" &&
        (drv_fpioa_set_pin_func(11, UART2_TXD) != 0 ||
         drv_fpioa_set_pin_func(12, UART2_RXD) != 0)) {
        std::fprintf(stderr, "[UART] UART2 pin configuration failed\n");
        close();
        return false;
    }
    drv_uart_inst_t port{};
    port.fd = fd_;
    struct uart_configure config{};
    config.baud_rate = baudrate;
    config.data_bits = DATA_BITS_8;
    config.stop_bits = STOP_BITS_1;
    config.parity = PARITY_NONE;
    config.bit_order = BIT_ORDER_LSB;
    config.invert = NRZ_NORMAL;
    struct uart_configure verified{};
    if (drv_uart_set_config(&port, &config) != 0 ||
        drv_uart_get_config(&port, &verified) != 0 || verified.baud_rate != config.baud_rate) {
        std::fprintf(stderr, "[UART] RT-Smart configuration failed for %s @ %d\n",
                     dev_path.c_str(), baudrate);
        close();
        return false;
    }
#else
    struct termios tty{};
    if (tcgetattr(fd_, &tty) != 0) {
        ::close(fd_);
        fd_ = -1;
        return false;
    }

    speed_t speed = B115200;
    if (baudrate == 921600) speed = B921600;
    else if (baudrate == 460800) speed = B460800;
    else if (baudrate == 230400) speed = B230400;
    else if (baudrate == 115200) speed = B115200;

    cfsetospeed(&tty, speed);
    cfsetispeed(&tty, speed);

    tty.c_cflag = (tty.c_cflag & ~CSIZE) | CS8;
    tty.c_cflag &= ~(PARENB | CSTOPB | CRTSCTS);
    tty.c_cflag |= (CLOCAL | CREAD);
    tty.c_iflag = 0;
    tty.c_oflag = 0;
    tty.c_lflag = 0;

    if (tcsetattr(fd_, TCSANOW, &tty) != 0) {
        ::close(fd_);
        fd_ = -1;
        return false;
    }
#endif
    std::printf("[UART] Opened %s @ %d bps OK\n", dev_path.c_str(), baudrate);
    return true;
#endif
}

void UartSender::close() {
#if !defined(K230_HOST_MOCK) && !defined(_WIN32)
    if (fd_ >= 0) {
        ::close(fd_);
    }
#endif
    fd_ = -1;
}

bool UartSender::send(const uint8_t* data, size_t len) {
    if (fd_ < 0 || !data || len == 0) return false;
#ifdef K230_HOST_MOCK
    return true;
#elif defined(_WIN32)
    return false;
#else
    size_t total = 0;
    int retries = 0;
    while (total < len) {
        ssize_t written = ::write(fd_, data + total, len - total);
        if (written > 0) {
            total += static_cast<size_t>(written);
            retries = 0;
            continue;
        }
        if (written < 0 && errno == EINTR) {
            continue;
        }
        if ((written == 0 || (written < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))) && retries < 5) {
            ++retries;
            ::usleep(100);
            continue;
        }
        return false;
    }
    return true;
#endif
}

} // namespace chess
