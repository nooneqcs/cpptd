#pragma once
#include <string>
#include <functional>
#include "types.h"

namespace ctp {
class MirpFeed {
public:
    // 阻塞运行：按 500ms/切片 从 pcap 回放，每个切片结束产一个 TickMsg
    void run(const std::string& pcap,int target_ino,double codec,double tick);
    std::function<void(const TickMsg&)> tick_cb;
};
} // namespace ctp
