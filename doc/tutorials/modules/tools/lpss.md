轻量发布订阅服务 —— LPSS {#tutorial_modules_lpss}
============

@author 赵曦
@date 2025/11/25
@version 1.0
@brief 模拟 ROS 2/DDS 的以数据为中心的轻量级发布订阅服务

@prev_tutorial{tutorial_modules_mqtt}

@next_tutorial{tutorial_modules_camera}

@tableofcontents

------

相关模块： @ref lpss ， @ref tutorial_table_of_content_rmvlmsg ， @ref tutorial_table_of_content_rmvlsrv

## 1 机制

### 1.1 简介

Lightweight Pub/Sub Service (LPSS)，即轻量发布订阅服务，通过模仿 ROS 2(DDS) 的去中心化设计，以数据为核心，使用扁平化POD（Plain Old Data）的序列化与反序列化方式，提供两层的服务发现机制，建立起数据输出端（发布者）与输入端（订阅者）之间的 UDPv4 单播或 SHM 共享内存的实时通信。

**当前版本**

<div class="full_width_table">
|  协议  |  版本  |   特殊说明   |
| :----: | :----: | :----------: |
|  NDP   |  ND02  | 无法向下兼容 |
|  EDP   |  ED02  | 无法向下兼容 |
|  MTP   |  MT02  | 无法向下兼容 |
</div>

### 1.2 服务发现

LPSS 分两步发现通信对象。节点先通过 NDP 发现同一域内的其他节点，再通过 EDP 交换各自的发布者和订阅者信息。

两个协议中的 GUID 均为非零的 64 位整数，按主机字节序写入。高 32 位为主机 MAC 地址的低 32 位，中间 16 位为进程 ID，低 16 位为实体 ID。其余多字节整数均按网络字节序（大端序）写入。

#### 1.2.1 节点发现协议

节点发现协议（Node Discovery Protocol，NDP）在 RMVL 中由 RNDP 实现。节点周期性地向 UDPv4 多播地址 `239.255.0.5` 发送心跳包，目标端口为 `7500 + domain_id`，其中 `domain_id` 为创建节点时指定的域 ID，默认为 0。

> ND02 报文由 16 字节的固定头部、定位器（Locator）列表、节点名称和可选扩展组成。以下偏移均从报文首字节开始计数。
>
> 1. 第 0～3 字节为 ASCII 标识符 `ND02`，第 4～11 字节为发送节点的 GUID。第 12、13 字节分别为节点支持的 EDP 和 MTP 版本号，当前均为 2。第 14 字节为定位器数量 LocatorNum，第 15 字节为心跳超时时间 HBT，单位为秒，不能为 0。
> 2. 从第 16 字节起，每个定位器占 6 字节，前 2 字节为 EDP 控制端口 Port，后 4 字节为 IPv4 地址 Addr。
> 3. 定位器列表后紧跟 1 字节的 NodeNameSize，随后是对应字节数的节点名称 NodeName。定位器数量和节点名称的字节数均不超过 255。
> 4. 节点名称后可追加多个 TLV 扩展项。每项依次包含 1 字节的类型、2 字节的值长度和对应长度的值。接收端校验长度后跳过未知扩展。

接收端根据心跳包的源地址选择匹配的定位器，用于后续 EDP 单播通信。若超过对端声明的 HBT 仍未收到心跳，接收端将移除该节点及其端点信息。

以含两个定位器、节点名为 `bot` 且无扩展的 RNDP 报文为例，字节布局如下：

<div class="full_width_table">
<table class="markdownTable">
<tr class="markdownTableHead">
  <th class="markdownTableHeadCenter">0 byte</th>
  <th class="markdownTableHeadCenter">1 byte</th>
  <th class="markdownTableHeadCenter">2 byte</th>
  <th class="markdownTableHeadCenter">3 byte</th>
  <th class="markdownTableHeadCenter">4 byte</th>
  <th class="markdownTableHeadCenter">5 byte</th>
  <th class="markdownTableHeadCenter">6 byte</th>
  <th class="markdownTableHeadCenter">7 byte</th>
</tr>
<tr class="markdownTableRowOdd">
  <td class="markdownTableBodyCenter"><code>'N'</code></td>
  <td class="markdownTableBodyCenter"><code>'D'</code></td>
  <td class="markdownTableBodyCenter"><code>'0'</code></td>
  <td class="markdownTableBodyCenter"><code>'2'</code></td>
  <td class="markdownTableBodyCenter" colspan="4">Node GUID</td>
</tr>
<tr class="markdownTableRowEven">
  <th class="markdownTableHeadCenter">8 byte</th>
  <th class="markdownTableHeadCenter">9 byte</th>
  <th class="markdownTableHeadCenter">10 byte</th>
  <th class="markdownTableHeadCenter">11 byte</th>
  <th class="markdownTableHeadCenter">12 byte</th>
  <th class="markdownTableHeadCenter">13 byte</th>
  <th class="markdownTableHeadCenter">14 byte</th>
  <th class="markdownTableHeadCenter">15 byte</th>
</tr>
<tr class="markdownTableRowOdd">
  <td class="markdownTableBodyCenter" colspan="4">Node GUID</td>
  <td class="markdownTableBodyCenter">EDP Version</td>
  <td class="markdownTableBodyCenter">MTP Version</td>
  <td class="markdownTableBodyCenter">LocatorNum</td>
  <td class="markdownTableBodyCenter">HBT</td>
</tr>
<tr class="markdownTableRowEven">
  <th class="markdownTableHeadCenter">16 byte</th>
  <th class="markdownTableHeadCenter">17 byte</th>
  <th class="markdownTableHeadCenter">18 byte</th>
  <th class="markdownTableHeadCenter">19 byte</th>
  <th class="markdownTableHeadCenter">20 byte</th>
  <th class="markdownTableHeadCenter">21 byte</th>
  <th class="markdownTableHeadCenter">22 byte</th>
  <th class="markdownTableHeadCenter">23 byte</th>
</tr>
<tr class="markdownTableRowOdd">
  <td class="markdownTableBodyCenter" colspan="2">Port 0</td>
  <td class="markdownTableBodyCenter" colspan="4">Addr 0</td>
  <td class="markdownTableBodyCenter" colspan="2">Port 1</td>
</tr>
<tr class="markdownTableRowEven">
  <th class="markdownTableHeadCenter">24 byte</th>
  <th class="markdownTableHeadCenter">25 byte</th>
  <th class="markdownTableHeadCenter">26 byte</th>
  <th class="markdownTableHeadCenter">27 byte</th>
  <th class="markdownTableHeadCenter">28 byte</th>
  <th class="markdownTableHeadCenter">29 byte</th>
  <th class="markdownTableHeadCenter">30 byte</th>
  <th class="markdownTableHeadCenter">31 byte</th>
</tr>
<tr class="markdownTableRowOdd">
  <td class="markdownTableBodyCenter" colspan="4">Addr 1</td>
  <td class="markdownTableBodyCenter">NodeNameSize</td>
  <td class="markdownTableBodyCenter" colspan="3">NodeName</td>
</tr>
</table>
</div>

#### 1.2.2 通信端点发现协议

通信端点发现协议（Endpoint Discovery Protocol，EDP）在 RMVL 中由 REDP 实现。发现新节点或本地端点发生变化时，节点通过 UDPv4 单播向对端发送本地发布者和订阅者的完整快照。接收端对比新旧快照，更新端点信息。

> ED02 报文由 19 字节的固定头部和 Count 条变长端点记录组成，报文总长度不超过 65507 字节。
>
> 1. 第 0～3 字节为 ASCII 标识符 `ED02`，第 4～11 字节为发送节点的 GUID，第 12～13 字节为会话编号 Session ID，第 14～15 字节为序列号 SYN，第 16 字节为确认标志 ACK，第 17～18 字节为端点数量 Count。
> 2. 从第 19 字节起，每条记录依次包含 8 字节的端点 GUID、2 字节的 Port、1 字节的 TopicSize、话题名 Topic、1 字节的 MsgtypeSize 和消息类型名 Msgtype。TopicSize 和 MsgtypeSize 分别表示紧随其后的字符串字节数，取值范围均为 1～63。
> 3. 同一快照内的端点 GUID 必须唯一，且主机和进程 ID 必须与发送节点一致。发布者的 Port 为 0，订阅者的 Port 为接收 MTP 数据的 UDPv4 端口。

快照与确认报文通过 ACK 区分：

- `ACK = 0` 表示快照，`Count = 0` 表示发送节点当前没有端点。发送端在收到确认前重发同一快照，期间发生的变化在确认后通过下一份快照同步。
- `ACK = 1` 表示确认，Count 必须为 0，报文仅含固定头部。接收端沿用原会话编号，将收到的 SYN 加 1 后填入确认报文的 SYN 字段，65535 加 1 后回绕到 0。收到同一会话内序列号和内容均相同的重复快照时，接收端再次确认，无需重复更新端点。

以仅含一个订阅者的 REDP 快照为例，话题名为 `/status`（7 字节），消息类型名为 `std/String`（10 字节），字节布局如下：

<div class="full_width_table">
<table class="markdownTable">
<tr class="markdownTableHead">
  <th class="markdownTableHeadCenter">0 byte</th>
  <th class="markdownTableHeadCenter">1 byte</th>
  <th class="markdownTableHeadCenter">2 byte</th>
  <th class="markdownTableHeadCenter">3 byte</th>
  <th class="markdownTableHeadCenter">4 byte</th>
  <th class="markdownTableHeadCenter">5 byte</th>
  <th class="markdownTableHeadCenter">6 byte</th>
  <th class="markdownTableHeadCenter">7 byte</th>
</tr>
<tr class="markdownTableRowOdd">
  <td class="markdownTableBodyCenter"><code>'E'</code></td>
  <td class="markdownTableBodyCenter"><code>'D'</code></td>
  <td class="markdownTableBodyCenter"><code>'0'</code></td>
  <td class="markdownTableBodyCenter"><code>'2'</code></td>
  <td class="markdownTableBodyCenter" colspan="4">Node GUID</td>
</tr>
<tr class="markdownTableRowEven">
  <th class="markdownTableHeadCenter">8 byte</th>
  <th class="markdownTableHeadCenter">9 byte</th>
  <th class="markdownTableHeadCenter">10 byte</th>
  <th class="markdownTableHeadCenter">11 byte</th>
  <th class="markdownTableHeadCenter">12 byte</th>
  <th class="markdownTableHeadCenter">13 byte</th>
  <th class="markdownTableHeadCenter">14 byte</th>
  <th class="markdownTableHeadCenter">15 byte</th>
</tr>
<tr class="markdownTableRowOdd">
  <td class="markdownTableBodyCenter" colspan="4">Node GUID</td>
  <td class="markdownTableBodyCenter" colspan="2">Session ID</td>
  <td class="markdownTableBodyCenter" colspan="2">SYN</td>
</tr>
<tr class="markdownTableRowEven">
  <th class="markdownTableHeadCenter">16 byte</th>
  <th class="markdownTableHeadCenter">17 byte</th>
  <th class="markdownTableHeadCenter">18 byte</th>
  <th class="markdownTableHeadCenter">19 byte</th>
  <th class="markdownTableHeadCenter">20 byte</th>
  <th class="markdownTableHeadCenter">21 byte</th>
  <th class="markdownTableHeadCenter">22 byte</th>
  <th class="markdownTableHeadCenter">23 byte</th>
</tr>
<tr class="markdownTableRowOdd">
  <td class="markdownTableBodyCenter">ACK</td>
  <td class="markdownTableBodyCenter" colspan="2">Count</td>
  <td class="markdownTableBodyCenter" colspan="5">Endpoint GUID</td>
</tr>
<tr class="markdownTableRowEven">
  <th class="markdownTableHeadCenter">24 byte</th>
  <th class="markdownTableHeadCenter">25 byte</th>
  <th class="markdownTableHeadCenter">26 byte</th>
  <th class="markdownTableHeadCenter">27 byte</th>
  <th class="markdownTableHeadCenter">28 byte</th>
  <th class="markdownTableHeadCenter">29 byte</th>
  <th class="markdownTableHeadCenter">30 byte</th>
  <th class="markdownTableHeadCenter">31 byte</th>
</tr>
<tr class="markdownTableRowOdd">
  <td class="markdownTableBodyCenter" colspan="3">Endpoint GUID</td>
  <td class="markdownTableBodyCenter" colspan="2">Port</td>
  <td class="markdownTableBodyCenter">TopicSize</td>
  <td class="markdownTableBodyCenter" colspan="2">Topic</td>
</tr>
<tr class="markdownTableRowEven">
  <th class="markdownTableHeadCenter">32 byte</th>
  <th class="markdownTableHeadCenter">33 byte</th>
  <th class="markdownTableHeadCenter">34 byte</th>
  <th class="markdownTableHeadCenter">35 byte</th>
  <th class="markdownTableHeadCenter">36 byte</th>
  <th class="markdownTableHeadCenter">37 byte</th>
  <th class="markdownTableHeadCenter">38 byte</th>
  <th class="markdownTableHeadCenter">39 byte</th>
</tr>
<tr class="markdownTableRowOdd">
  <td class="markdownTableBodyCenter" colspan="5">Topic</td>
  <td class="markdownTableBodyCenter">MsgtypeSize</td>
  <td class="markdownTableBodyCenter" colspan="2">Msgtype</td>
</tr>
<tr class="markdownTableRowEven">
  <th class="markdownTableHeadCenter">40 byte</th>
  <th class="markdownTableHeadCenter">41 byte</th>
  <th class="markdownTableHeadCenter">42 byte</th>
  <th class="markdownTableHeadCenter">43 byte</th>
  <th class="markdownTableHeadCenter">44 byte</th>
  <th class="markdownTableHeadCenter">45 byte</th>
  <th class="markdownTableHeadCenter">46 byte</th>
  <th class="markdownTableHeadCenter">47 byte</th>
</tr>
<tr class="markdownTableRowOdd">
  <td class="markdownTableBodyCenter" colspan="8">Msgtype</td>
</tr>
</table>
</div>

### 1.3 数据传输

#### 1.3.1 话题消息传输协议

即 Message Transfer Protocol(MTP)， @ref lpss 提供的 RMTP 是话题消息传输协议的 RMVL 实现，具有标准 MTP 协议和 MTP 扩展两部分，其中

- 标准 MTP 协议：跨主机时使用 UDPv4 单播，采用标准的 MTP 报文；
- MTP 扩展：同一主机内的通信优先使用 SHM 共享内存。

**标准 MTP 协议——UDP报文格式**

每个 MT02 数据报由 Header 和当前分片的 Payload 组成。设话题名称的 UTF-8 字节数为 \f$M\f$，消息类型名称的字节数为 \f$N\f$，Header 长度为 \f$H=16+M+N\f$ 字节。即使消息不需要分片，也使用相同的头部格式。

| 字节偏移 | 长度（字节） | 字段 | 含义 |
| :--- | :--- | :--- | :--- |
| 0 | 4 | Magic | 固定 ASCII 标识 `MT02` |
| 4 | 1 | TopicSize | 低 6 位表示 \f$M\f$，发送时高 2 位为 0 |
| 5 | \f$M\f$ | Topic | 话题名称，不包含字符串终止符 |
| \f$5+M\f$ | 1 | TypeSize | 低 6 位表示 \f$N\f$，发送时高 2 位为 0 |
| \f$6+M\f$ | \f$N\f$ | Type | 消息类型名称，不包含字符串终止符 |
| \f$6+M+N\f$ | 2 | Sequence | 消息序列号，同一条消息的所有分片使用相同序列号 |
| \f$8+M+N\f$ | 2 | FragmentId | 分片编号，从 0 开始连续递增 |
| \f$10+M+N\f$ | 4 | TotalSize | 完整消息的序列化载荷总字节数，不包含各分片头部 |
| \f$14+M+N\f$ | 2 | PayloadSize | 当前分片的载荷字节数 |
| \f$16+M+N\f$ | PayloadSize | Payload | 当前分片的序列化数据 |

话题名称和消息类型名称均不能超过 63 字节。Sequence、FragmentId、TotalSize 和 PayloadSize 使用大端序（网络字节序），Payload 的编码则由消息的序列化实现决定。

**标准 MTP 协议——分片与重组**

发送端根据出站接口的 MTU 计算每个分片可承载的数据量，扣除 IPv4、UDP 和 MT02 头部后分片发送。单条消息最多使用 65536 个分片，Sequence 为 16 位无符号整数，递增后循环使用。

接收端以来源 IP、来源端口和 Sequence 区分待重组的消息，校验话题、类型、分片长度和总长度，并按 FragmentId 排序。只有分片编号从 0 开始连续、累加载荷长度等于 TotalSize 时，才交给消息反序列化处理。空载荷使用 FragmentId、TotalSize、PayloadSize 均为 0 的单个数据报。

重组过程受以下参数限制：

- `rm::para::lpss_param.MTP_FRAGMENT_TIMEOUT`：未完成消息自最近一次分片更新起的超时时间，默认为 1000 ms，接收后续数据报时清理超时记录。
- `rm::para::lpss_param.MTP_REASSEMBLY_MAX_BYTES`：每个读取器缓存的分片载荷总字节数上限，默认为 16777216 字节（16 MiB），单条消息的 TotalSize 也不能超过该值。缓存不足时会移除其他较旧的重组记录。

@note MT02 提供分片重组，不提供 ACK 或超时重传。缺少分片的消息不会交给订阅回调，也不保证所有发布消息都能到达。

**MTP 扩展——共享内存通道**

同机端点匹配后，RMTP 根据发布端与订阅端的 GUID 创建独立的 `LatestBytesSHM` 通道，共享内存名称为 `lpss_mtp_<writer_guid>_<reader_guid>`，其中 GUID 使用完整 64 位值的十进制表示。共享内存直接保存序列化后的完整载荷，不套用上述 UDP 分片头部。

发布端写入共享内存后，向订阅端的数据端口发送内容为 `MSHM` 的 UDP 通知，唤醒接收端读取。接收端通过共享内存序列号判断是否有新数据。该通道只保留最新值，连续发布时尚未读取的旧值可能被覆盖，不是逐条消息队列。共享内存的载荷容量使用 `MTP_REASSEMBLY_MAX_BYTES`。

#### 1.3.2 序列化与反序列化

RMVL 自动生成的消息代码使用紧凑二进制序列化 / 反序列化，按字段写入数据，不传输 C++ 对象的内存填充。标量数据使用本机字节序，通信双方需要使用兼容的消息定义和数据表示。这与 MT02 头部使用网络字节序是两回事。

用户可以通过定义消息类型的 `*.msg` 文件，使用 RMVL 提供的代码生成工具生成对应的 C++ 代码文件，从而简化消息类型的创建过程。

RMVL 内置了一些常用的消息类型，用户可以直接使用这些消息类型，而无需自行定义和生成代码。同时，RMVL 提供了 `rmvl_generate_msg` 的 CMake 函数，可以辅助用户完成自定义消息类型的代码生成过程，详情可参考 @ref tutorial_table_of_content_rmvlmsg 。

### 1.4 Service/Client 模型

Service/Client 是架设在既有发布订阅框架之上的高层服务模型，用于表达“一次请求对应一次响应”的远程调用关系。它并不绕过前文介绍的节点发现、端点发现和 MTP 数据传输，而是复用这些底层能力：创建 Service 时会在内部创建请求订阅端和响应发布端，创建 Client 时会在内部创建请求发布端和响应订阅端。

异步 Service/Client 使用两个保留话题承载服务请求和响应：`lq/<service>` 传输请求，`lr/<service>` 传输响应。STP（Service Transport Protocol）在业务消息前添加客户端端点 GUID 和调用序列号；该整体作为 MTP Payload 发送，因此 MTP 仍统一负责 UDP 分片重组以及 SHM/UDP 通道选择。

Service/Client 仅在 C++20 异步接口中提供。每个 Client 同时只允许一个未完成调用；服务回调用于短时操作并按请求顺序执行。服务类型由 `*.srv` 文件定义，定义及代码生成方式参见 @ref tutorial_table_of_content_rmvlsrv 。

## 2 发布订阅模型使用方法

LPSS 提供了简单易用的发布者与订阅者接口，用户可以方便地创建发布者与订阅者，实现节点间的数据通信。本节分别展示同步模式和异步模式下的发布订阅用法。

### 2.1 同步模式使用示例

同步模式下，每个节点内部维护了必要的工作线程。以下示例展示了如何使用 LPSS 创建发布者与订阅者。

#### 2.1.1 发布者示例

下面的示例展示了如何创建一个发布者，该发布者每隔 100 毫秒发布一次包含递增计数值的字符串消息。

```cpp
// RMVL 内置的第三方 fmt 库，用于格式化字符串，不需要 fmt 库的不用包含该头文件
#include <fmt/format.h>
// LPSS 节点功能的头文件
#include <rmvl/lpss/node.hpp>
// 内置的 std 分组的 String 消息类型头文件
#include <rmvlmsg/std/string.hpp>

using namespace std::chrono_literals; // 使用时间字面量，如 100ms、5s 等
using namespace rm;                   // 使用 RMVL 提供的命名空间

int main() {
    // 创建 LPSS 节点
    auto nd = lpss::Node("pub_node");
    // 创建发布者，发布 String 类型的消息到 /topic 话题
    auto publisher = nd.createPublisher<msg::String>("/topic");

    // 准备消息类型
    auto msg = msg::String();
    uint16_t count{};

    // 循环发布消息
    while (true) {
        // sleep 是为了模拟程序可能执行的其他功能
        std::this_thread::sleep_for(100ms);
        // 设置消息内容，这里使用的是 RMVL 内置的第三方 fmt 库，也可以使用别的方式进行设置
        msg.data = fmt::format("Times: {}", count++);
        // 发布消息，这一步会完成消息的序列化和传输
        publisher.publish(msg);
    }
    return 0;
}
```

#### 2.1.2 订阅者示例

下面展示了如何创建一个订阅者，该订阅者订阅 `/topic` 话题的字符串消息，并在收到消息时打印消息内容。

```cpp
#include <fmt/format.h>
#include <rmvl/lpss/node.hpp>
#include <rmvlmsg/std/string.hpp>

using namespace std::chrono_literals;
using namespace rm;

int main() {
    // 创建 LPSS 节点
    auto nd = lpss::Node("sub_node");
    // 创建订阅者，订阅 /topic 话题的 String 类型的消息
    auto subscriber = nd.createSubscriber<msg::String>(
        "/topic", [](const msg::String &msg) {
            // 收到消息后的回调函数，这里使用的是 lambda 表达式，内部仅简单地打印收到的消息内容
            fmt::println("I heard: '{}'", msg.data);
        });

    while (true) {
        // 下面的 sleep 只是为了保持程序运行，可以在这里执行其他功能
        std::this_thread::sleep_for(1s);
    }
}
```

@warning 订阅者的回调函数是在 LPSS 内部的线程中执行的，如果用户定义了多个订阅者，这些订阅者的回调函数可能会在不同的线程中并发执行。因此，用户在编写回调函数时<u><i><b>需要注意线程安全问题</b></i></u>，避免在回调函数中使用非线程安全的资源，或者使用适当的同步机制来保护共享资源，如果想避免这一问题，可以考虑使用下文异步模式的发布订阅服务。

### 2.2 异步模式使用示例

LPSS 同样支持异步模式的发布订阅服务，均定义在 `::rm::lpss::async` 命名空间中。内部使用 coroutine + epoll/IOCP 的方式创建发布者与订阅者，实现更加灵活的数据通信，但需要 C++20 的支持，详情请参见 @ref tutorial_modules_coro 。下面的示例展示了如何使用异步模式创建发布者与订阅者。

#### 2.2.1 异步发布者示例

异步模式的 LPSS 节点增加了定时器功能，可以方便地实现周期性任务。下面的示例展示了如何创建一个异步发布者，该发布者每隔 20 毫秒发布一次包含递增计数值的字符串消息。

```cpp
#include <fmt/format.h>

#include <rmvl/lpss/node.hpp>
#include <rmvlmsg/std/string.hpp>

using namespace rm;
using namespace std::chrono_literals;

class MyPublisher : public lpss::async::Node {
public:
    MyPublisher(std::string_view name) : lpss::async::Node(name) {
        _pub = this->createPublisher<msg::String>("/topic");
        _timer = this->createTimer(20ms, [this]() {
            auto msg = msg::String{};
            msg.data = fmt::format("Async Times: {}", _count++);
            _pub->publish(msg);
        });
    }
  
private:
    uint16_t _count{};
    lpss::async::Publisher<msg::String>::ptr _pub{};
    lpss::async::Timer::ptr _timer{};
};

int main() {
    auto node = MyPublisher("async_pub_node");
    node.spin();
    return 0;
}
```

#### 2.2.2 异步订阅者示例

下面展示了如何创建一个异步订阅者，该订阅者订阅 `/topic` 话题的字符串消息，并在收到消息时打印消息内容。

```cpp
#include <fmt/format.h>

#include <rmvl/lpss/node.hpp>
#include <rmvlmsg/std/string.hpp>

using namespace rm;

class MySubscriber : public lpss::async::Node {
public:
    MySubscriber(std::string_view name) : lpss::async::Node(name) {
        _sub = this->createSubscriber<msg::String>("/topic", [](const msg::String &msg) {
            fmt::println("Async I heard: '{}'", msg.data);
        });
    }

private:
    lpss::async::Subscriber<msg::String>::ptr _sub{};
};

int main() {
    auto node = MySubscriber("async_sub_node");
    node.spin();
    return 0;
}
```

## 3 服务/客户端模型使用方法

Service/Client 模型用于表达带响应的服务调用关系，均定义在 `::rm::lpss::async` 命名空间中。以下示例使用内置的 `std/SetBool` 服务，服务端和客户端分别放在两个源文件中运行。

### 3.1 服务端示例

在 `server.cpp` 中创建服务端节点。服务端收到请求后返回是否成功以及提示信息。

```cpp
#include <rmvl/lpss/node.hpp>
#include <rmvlsrv/std/set_bool.hpp>

using namespace rm;

int main() {
    // 创建 LPSS 异步节点
    auto node = lpss::async::Node("set_bool_server");
    // 创建服务，服务名为 /set_enabled，服务类型为 std/SetBool
    auto service = node.createService<srv::SetBool>("/set_enabled", [](const srv::SetBool::Request &request, srv::SetBool::Response &response) {
        response.success = true;
        response.message = request.data ? "enabled" : "disabled";
    });
    node.spin();
}
```

### 3.2 客户端示例

在 `client.cpp` 中创建客户端节点。`call()` 返回可等待的异步任务，超时或同一 Client 上发生并发调用时返回 `std::nullopt`。下面的示例不额外派生节点类，而是像 ROS 2 minimal client 一样在 `main()` 中创建节点、客户端和请求任务。

```cpp
#include <fmt/format.h>

#include <rmvl/lpss/node.hpp>
#include <rmvlsrv/std/set_bool.hpp>

using namespace rm;

rm::async::Task<> request(lpss::async::Node &node, lpss::async::Client<srv::SetBool>::ptr client) {
    srv::SetBool::Request request{};
    request.data = true;

    auto response = co_await client->call(request);
    if (response)
        fmt::println("{}", response->message);
    else
        fmt::println("service call timeout");
    node.shutdown();
}

int main() {
    lpss::async::Node node("set_bool_client");
    auto client = node.createClient<srv::SetBool>("/set_enabled");
    // 生成异步请求任务
    node.create_task(request, std::ref(node), client);

    node.spin();
}
```

运行时，先启动 `server.cpp` 对应的服务端程序，再启动 `client.cpp` 对应的客户端程序即可。

## 4 创建自定义消息类型

除了使用 RMVL 内置的消息类型外，用户还可以自定义消息类型，并使用这些自定义的消息类型创建发布者与订阅者。下面的示例展示了如何定义一个自定义的消息类型，并使用该消息类型创建异步的发布者与订阅者。

### 4.1 创建项目结构

首先可以创建一个项目，假设项目名称为 `demo`，并在其中创建

- `custom_msg` 目录，用于存放自定义的消息类型文件，以及自动生成的代码；
- `src` 目录，用于存放发布者与订阅者的源代码文件；
- `CMakeLists.txt` 文件，用于配置项目的构建过程。

### 4.2 文件内容

基本内容：

<div class="tabbed">

- <b class="tab-title">CMakeLists.txt</b>

  <div class="fragment">
  <div class="line"><span class="keyword">cmake_minimum_required</span>(VERSION 3.16)</div>
  <div class="line"><span class="keyword">project</span>(LPSSDemo)</div>
  <div class="line"></div>
  <div class="line"><span class="keyword">set</span>(CMAKE_CXX_STANDARD 20)</div>
  <div class="line"><span class="keyword">set</span>(CMAKE_CXX_STANDARD_REQUIRED ON)</div>
  <div class="line"></div>
  <div class="line"><span class="comment"># 查找 RMVL 包，其中包含了自动代码生成的功能</span></div>
  <div class="line"><span class="keyword">find_package</span>(RMVL REQUIRED)</div>
  <div class="line"></div>
  <div class="line"><span class="comment"># 添加子目录</span></div>
  <div class="line"><span class="keyword">add_subdirectory</span>(custom_msg)</div>
  <div class="line"></div>
  <div class="line"><span class="comment"># 添加发布者和订阅者的可执行文件</span></div>
  <div class="line"><span class="keywordflow">foreach</span>(m pub sub)</div>
  <div class="line">&nbsp;&nbsp;<span class="keyword">rmvl_add_exe</span>(${m}</div>
  <div class="line">&nbsp;&nbsp;&nbsp;&nbsp;<span class="keyword">SOURCES</span> src/${m}.cpp</div>
  <div class="line">&nbsp;&nbsp;&nbsp;&nbsp;<span class="keyword">DEPENDS</span> lpss custom_msg</div>
  <div class="line">&nbsp;&nbsp;)</div>
  <div class="line"><span class="keywordflow">endforeach</span>()</div>
  </div>

- <b class="tab-title">src/pub.cpp</b>

  在 `src` 目录下创建 `pub.cpp` 文件，实现异步发布者：

  ```cpp
  #include <rmvl/lpss.hpp>

  #include "rmvlmsg/my_custom_msg.hpp"

  using namespace std::chrono_literals;
  using namespace rm;

  class CustomMsgPublisher : public lpss::async::Node {
  public:
      CustomMsgPublisher(std::string_view name) : lpss::async::Node(name) {
          _pub = this->createPublisher<msg::MyCustomMsg>("/my_custom_topic");
          _timer = this->createTimer(50ms, [this]() {
              msg::MyCustomMsg msg;
              msg.id = _count++;
              msg.name = "Message_" + std::to_string(msg.id);
              msg.is_active = (msg.id % 2 == 0);
              _pub->publish(msg);
          });
      }

  private:
      int32_t _count{};
      lpss::async::Publisher<msg::MyCustomMsg>::ptr _pub{};
      lpss::async::Timer::ptr _timer{};
  };

  int main() {
      auto nd = CustomMsgPublisher("custom_msg_pub_node");
      nd.spin();
  }
  ```

- <b class="tab-title">src/sub.cpp</b>

  在 `src` 目录下创建 `sub.cpp` 文件，实现异步订阅者：

  ```cpp
  #include <fmt/format.h>
  #include <rmvl/lpss.hpp>

  #include "rmvlmsg/my_custom_msg.hpp"

  using namespace std::chrono_literals;
  using namespace rm;

  class CustomMsgSubscriber : public lpss::async::Node {
  public:
      CustomMsgSubscriber(std::string_view name) : lpss::async::Node(name) {
          _sub = this->createSubscriber<msg::MyCustomMsg>(
              "/my_custom_topic", [](const msg::MyCustomMsg &msg) {
                  fmt::println("ID: {}, Name: {}, Active: {}", msg.id, msg.name, msg.is_active);
              });
      }

  private:
      lpss::async::Subscriber<msg::MyCustomMsg>::ptr _sub{};
  };

  int main() {
      auto nd = CustomMsgSubscriber("custom_msg_sub_node");
      nd.spin();
  }
  ```

</div>

然后在 `custom_msg` 目录下创建

- `msg` 目录，用于存放自定义的消息类型定义文件；
- `CMakeLists.txt` 文件，配置消息类型的代码生成。

<div class="tabbed">

- <b class="tab-title">MyCustomMsg.msg</b>

  在 `msg` 目录下创建 `MyCustomMsg.msg` 文件，定义自定义的消息类型：

  <div class="fragment">
  <div class="line"><span class="comment"># MyCustomMsg.msg</span></div>
  <div class="line"></div>
  <div class="line"><span class="keywordtype">int32</span> id</div>
  <div class="line"><span class="keywordtype">string</span> name</div>
  <div class="line"><span class="keywordtype">bool</span> is_active</div>
  </div>

- <b class="tab-title">CMakeLists.txt</b>

  <div class="fragment">
  <div class="line"><span class="comment"># 生成自定义消息类型的代码</span></div>
  <div class="line"><span class="keyword">rmvl_generate_msg</span>(MyCustomMsg)</div>
  <div class="line"><span class="comment"># 添加模块</span></div>
  <div class="line"><span class="keyword">rmvl_add_module</span>(custom_msg)</div>
  </div>

</div>

### 4.3 构建与运行

在项目根目录下运行以下命令进行构建，并运行发布者：

<div class="fragment">
<div class="line"><span class="comment"># Build</span></div>
<div class="line"><span class="keywordflow">mkdir</span> build &amp;&amp; <span class="keywordflow">cd</span> build</div>
<div class="line"><span class="keywordflow">cmake</span> ..</div>
<div class="line"><span class="keywordflow">cmake</span> <span class="comment">\-\-build</span> .</div>
<div class="line"></div>
<div class="line"><span class="comment"># Run</span></div>
<div class="line">./pub</div>
</div>

然后在另一个终端中运行订阅者，记得进入 build 目录：

<div class="fragment">
<div class="line">./sub</div>
</div>
