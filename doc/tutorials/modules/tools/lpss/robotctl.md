机器人控制 {#tutorial_modules_lpss_robotctl}
============

@author 赵曦
@date 2026/04/29
@version 1.0
@brief 本教程介绍了 LPSS 机器人扩展中的控制功能，展示了如何使用该功能进行机器人控制。

@prev_tutorial{tutorial_modules_lpss_robotpln}

@next_tutorial{tutorial_modules_lpss_robotdemo}

@tableofcontents

------

相关模块： @ref lpss_robot

## 1 概述

`rm::lpss::RobotController` 负责轨迹的提交、校验和采样，将规划好的轨迹转化为实时的关节控制指令。

## 2 快速开始

### 2.1 创建控制器

```cpp
#include <rmvl/lpss/robot.hpp>

using namespace rm;

// 创建控制器，指定要控制的关节
lpss::RobotController controller({"joint1", "joint2", "joint3"});
```

### 2.2 提交轨迹

```cpp
// 获取规划的轨迹
msg::JointTrajectory traj = planner.plan(target);

// 提交轨迹
if (!controller.submit(traj)) {
    std::cerr << "轨迹提交失败" << std::endl;
    return;
}
```

### 2.3 实时采样控制指令

在控制循环中按实时时钟采样轨迹，下文的 `sendCommand` 函数代表将控制指令发送到电机驱动器的接口，需要根据实际硬件接口进行实现：

<div class="tabbed">

- <b class="tab-title">异步模式（C++20）</b>

  ```cpp
  class ControlNode : public lpss::async::Node {
  public:
      ControlNode() : lpss::async::Node("controller") {
          // 提交轨迹
          /* submit trajectory */
          // 100Hz 控制频率
          _timer = this->createTimer(10ms, [this]() {
              // 获取反馈
              /* get feedback */
              // 采样当前时刻的控制指令
              msg::JointState cmd = _controller.sample(_feedback);
              // 发送到电机驱动器
              sendCommand(cmd);
          });
      }
  private:
      lpss::RobotController _controller{{"joint1", "joint2", "joint3"}};
      msg::JointState _feedback;
  };
  ```

- <b class="tab-title">同步模式</b>

  ```cpp
  // 提交轨迹
  /* submit trajectory */
  while (true) {
      // 获取反馈状态
      /* get feedback */
      // 采样当前时刻的控制指令
      msg::JointState cmd = controller.sample(feedback);
      // 发送到电机驱动器
      sendCommand(cmd);
      // 100 Hz 控制频率
      std::this_thread::sleep_for(10ms);
  }
  ```

</div>

### 2.4 重置控制器

```cpp
controller.reset();  // 清空缓存，准备新轨迹
```

## 3 状态发布（可选）

### 3.1 发布机器人状态用于可视化

<div class="tabbed">

- <b class="tab-title">异步模式（C++20）</b>

  ```cpp
  class StateNode : public lpss::async::Node {
  public:
      StateNode() : lpss::async::Node("robot_state") {
          _planner.load("/path/to/robot.urdf");
          _pub = lpss::async::RobotStatePublisher::create("robot", *this, _planner, 50);
        
          // 定期更新机器人状态
          _timer = this->createTimer(40ms, [this]() {
              msg::JointState state;
              state.name = {"joint1", "joint2", "joint3"};
              state.position = {/* 当前角度 */};
            
              _planner.update(state);
          });
      }

  private:
      lpss::RobotPlanner _planner;
      lpss::async::RobotStatePublisher::ptr _pub;
      lpss::async::Timer::ptr _timer;
  };

  int main() {
      auto node = StateNode();
      node.spin();
  }
  ```

- <b class="tab-title">同步模式</b>

  ```cpp
  int main() {
      auto node = lpss::Node("robot_state");
      lpss::RobotPlanner planner("/path/to/robot.urdf");

      // 创建状态发布者，50ms 周期发布 TF
      lpss::RobotStatePublisher pub("robot", node, planner, 50);

      while (true) {
          // 从传感器获取当前关节状态
          msg::JointState state;
          // 更新状态
          planner.update(state);
      }
  }
  ```

</div>

状态发布者使用机器人名称隔离不同模型的话题。以上示例会周期性发布 `robot/tf` 中的活动关节变换，并以 1 s 周期发布 `robot/tf_static` 中的固定关节变换和 `robot/robot_description`。静态 TF 采用低频重复发布，以保证后启动的 LPSS 订阅者也能获取完整机器人坐标树。

### 3.2 坐标变换系统

`lpss::tf` 提供与 ROS 2 TF2 职责相近的四个组件：`Broadcaster` 发布随时间变化的坐标关系，`StaticBroadcaster` 发布固定坐标关系，`Listener` 订阅两类 TF 并持续写入线程安全的 `Buffer`，`Buffer` 则负责坐标树校验、动态历史缓存、插值和跨坐标系查询。机器人名称同时作为话题隔离前缀，例如名称为 `robot` 时使用 `robot/tf` 和 `robot/tf_static`。

```cpp
#include <rmvl/lpss/node.hpp>
#include <rmvl/lpss/transform.hpp>

using namespace rm;

int main() {
    lpss::Node node("tf_node");
    lpss::tf::Buffer buffer;
    lpss::tf::Listener listener("robot", node, buffer);
    lpss::tf::Broadcaster broadcaster("robot", node);
    lpss::tf::StaticBroadcaster static_broadcaster("robot", node);

    msg::TransformStamped transform;
    transform.header.stamp = lpss::now();
    transform.header.frame_id = "base_link";
    transform.child_frame_id = "sensor_link";
    transform.transform.rotation.w = 1.0;
    broadcaster.send(transform);

    // 本地立即查询时直接写入缓存，无需等待监听器收到消息
    buffer.set(transform);

    // 查询传感器数据采样时刻的变换，传入零时间 {} 表示路径上的最新公共时间
    const msg::Time sensor_stamp = transform.header.stamp;
    auto result = buffer.lookup("base_link", "sensor_link", sensor_stamp);
    if (!result)
        return static_cast<int>(result.status);
    return 0;
}
```

`Listener`、`Broadcaster` 和 `StaticBroadcaster` 均由传入的 `Node` 提供通信资源，因此 Node 必须比这些对象存活更久；`Buffer` 也必须比 Listener 存活更久。LPSS 当前没有持久化 QoS，后启动的监听器无法收到此前仅发布一次的静态 TF，因此通用 `StaticBroadcaster` 只负责发布，是否重发由业务层决定；`RobotStatePublisher` 默认每 1 s 重发一次静态 TF。

## 4 工程部署建议

与 `ros2_control` 不同，`RobotController` 不一定需要部署在硬件近端的实时系统中。根据实际应用场景，可以将 `RobotController` 部署在控制端，采样后通过 LPSS 发布订阅机制与硬件执行层设备进行通信，传输实际的关节状态和控制指令，也可以将 `RobotController` 部署在执行端，采样后直接通过本地接口控制电机驱动器。
