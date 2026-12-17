#pragma once

#include <memory>
#include "ai_pipeline.hpp"

namespace chess {

class DebugPreview {
public:
    DebugPreview();
    ~DebugPreview();
    bool start(const AppConfig& cfg);
    void submit(InferenceResult& result);
    void update_stats(float fps, unsigned uart_packets);
    void stop();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace chess
