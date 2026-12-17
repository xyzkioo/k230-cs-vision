#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>
#include "config.hpp"

#ifndef K230_HOST_MOCK
#include "k_video_comm.h"
#endif

namespace chess {

class DebugPreview;

struct RawFrame {
    uint32_t timestamp_ms = 0;
    int width = 0;
    int height = 0;
    uint64_t phys_addr = 0;
    uint8_t* virt_addr = nullptr;
    size_t byte_size = 0;
    std::vector<uint8_t> mock_buf;
    int vicap_pool_handle = -1;
#ifndef K230_HOST_MOCK
    k_video_frame_info vicap_frame{};
#endif
};

template <typename T>
class LatestSlot {
public:
    bool push_and_return_dropped(T item, T& dropped_old) {
        bool had_old = false;
        {
            std::lock_guard<std::mutex> lk(mtx_);
            if (has_data_) {
                dropped_old = std::move(latest_);
                had_old = true;
            }
            latest_ = std::move(item);
            has_data_ = true;
        }
        cv_.notify_one();
        return had_old;
    }

    void push(T item) {
        T unused{};
        push_and_return_dropped(std::move(item), unused);
    }

    bool wait_pop(T& out, const std::atomic<bool>& running) {
        std::unique_lock<std::mutex> lk(mtx_);
        cv_.wait(lk, [&] { return has_data_ || !running.load(); });
        if (!has_data_) return false;
        out = std::move(latest_);
        has_data_ = false;
        return true;
    }

    bool try_pop(T& out) {
        std::unique_lock<std::mutex> lk(mtx_, std::try_to_lock);
        if (!lk || !has_data_) return false;
        out = std::move(latest_);
        has_data_ = false;
        return true;
    }

    void try_push(T item) {
        std::unique_lock<std::mutex> lk(mtx_, std::try_to_lock);
        if (!lk) return;
        latest_ = std::move(item);
        has_data_ = true;
    }

    void wake_all() {
        std::lock_guard<std::mutex> lk(mtx_);
        cv_.notify_all();
    }

private:
    std::mutex mtx_;
    std::condition_variable cv_;
    T latest_{};
    bool has_data_ = false;
};

class CameraCapture {
public:
    explicit CameraCapture(const AppConfig& cfg);
    ~CameraCapture();

    bool init(DebugPreview* preview = nullptr);
    void deinit();

    bool grab_frame(RawFrame& frame, int timeout_ms = 100);
    void release_frame(RawFrame& frame);

private:
    AppConfig cfg_;
    bool initialized_ = false;
#ifndef K230_HOST_MOCK
    bool vb_initialized_ = false;
    bool vicap_initialized_ = false;
#endif
    uint32_t mock_seq_ = 0;
};

} // namespace chess
