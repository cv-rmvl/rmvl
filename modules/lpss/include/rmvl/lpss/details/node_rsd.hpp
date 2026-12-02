/**
 * @file node_rsd.hpp
 * @author zhaoxi (535394140@qq.com)
 * @brief RMVL 发现协议定义实现
 * @version 1.0
 * @date 2025-12-04
 *
 * @copyright Copyright 2025 (c), zhaoxi
 *
 */

#pragma once

#include <chrono>
#include <optional>
#include <unordered_map>

#include "node_util.hpp"

namespace rm::lpss {

//! @cond

//! 按 EDP、MTP 的顺序返回本地支持的最高版本
constexpr std::tuple<uint8_t, uint8_t> protocolVersions() noexcept { return {2, 2}; }

//! RNDP 公告中的 TLV 类型
enum class ExtendType : uint8_t {
    // undefined
};

//! RNDP 节点公告，名称后可附加 TLV 扩展
struct RNDPMessage {
    std::string serialize() const noexcept;

    static std::optional<RNDPMessage> deserialize(std::string_view data) noexcept;

    Guid guid{};
    uint8_t edp_version{};
    uint8_t mtp_version{};
    uint8_t heartbeat_timeout{};     //!< 心跳超时，单位为秒
    std::vector<Locator> locators{}; //!< REDP 控制消息的单播定位器
    std::string name{};
};

struct REDPEndpoint {
    Guid guid{};
    uint16_t port{}; //!< 0 表示 Writer
    std::string topic{};
    std::string msgtype{};
};

//! REDP 完整端点快照或 ACK
struct REDPMessage {
    Guid source{};
    uint16_t session_id{};
    uint16_t syn{};
    bool ack{};
    std::vector<REDPEndpoint> snapshot{};

    std::string serialize() const;
    static std::optional<REDPMessage> deserialize(std::string_view data) noexcept;
};

struct CompatibleProtocol {
    uint8_t edp{2}, mtp{2};
};

CompatibleProtocol negotiate(uint8_t cur_edp, uint8_t cur_mtp, uint8_t peer_edp, uint8_t peer_mtp) noexcept;

bool sameREDPEndpoint(const REDPEndpoint &a, const REDPEndpoint &b) noexcept;

bool snapshotBelongsToPeer(Guid peer, const std::vector<REDPEndpoint> &snapshot) noexcept;

uint16_t initialREDPSyn();

bool countREDPEndpointSize(size_t &total, std::string_view topic, std::string_view type) noexcept;

//! 每个对端最多保留一份待确认快照，期间的端点变更合并到下一份
class REDPSender {
public:
    REDPSender(Guid local, Guid peer, uint16_t session_id)
        : _local(local), _peer(peer), _session_id(session_id), _next(initialREDPSyn()) {}

    void markDirty() noexcept { _dirty = true; }

    std::optional<REDPMessage> request(const std::vector<REDPEndpoint> &snapshot);

    bool confirm(const REDPMessage &ack, const std::vector<REDPEndpoint> &snapshot);

    bool waiting() const noexcept { return _pending.has_value(); }

    bool dirty() const noexcept { return _dirty; }

private:
    Guid _local{}, _peer{};
    uint16_t _session_id{}, _next{};
    std::optional<REDPMessage> _pending{};
    bool _dirty{};
};

class REDPReceiver {
public:
    struct Result {
        bool applied{};
        bool session_started{};
        REDPMessage ack{};
    };
    explicit REDPReceiver(Guid peer) : _peer(peer) {}
    std::optional<Result> accept(const REDPMessage &request, Guid local);
    const std::vector<REDPEndpoint> &snapshot() const noexcept { return _snapshot; }

private:
    Guid _peer{};
    bool _initialized{};
    uint16_t _session_id{}, _last_syn{};
    std::vector<REDPEndpoint> _snapshot{};
};

//! 某个对端的 REDP 收发状态
struct REDPSession {
    Locator locator{};
    REDPSender sender;
    REDPReceiver receiver;

    REDPSession(Guid local, Guid peer, Locator loc, uint16_t session_id)
        : locator(loc), sender(local, peer, session_id), receiver(peer) {}
};

bool sendREDPMessage(DgramSocket &socket, Locator locator, const REDPMessage &message);

struct NodeStorageInfo {
    RNDPMessage rndp_msg{};
    std::chrono::time_point<std::chrono::steady_clock> last_alive{};
    Locator ctrl_loc{};
    CompatibleProtocol selected{};
};

struct DiscoveredReaderStorageInfo {
    std::unordered_map<Guid, Locator, GuidHash> readers;
    std::string msgtype;
};

Locator selectBestLocator(std::array<uint8_t, 4> target_ip, const RNDPMessage &rndp_msg);

//! @endcond

} // namespace rm::lpss
