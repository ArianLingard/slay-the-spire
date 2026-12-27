// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.
#pragma once

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#if defined(_MSC_VER)
#pragma comment(lib, "Ws2_32.lib")
#endif
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#endif
#include <chrono>
#include <string>
#include "coop/coop_game.h"
#include "coop/view_codec.h"

namespace sts::coop {

// 同一份 Room 在 Windows（Winsock）和 Linux/POSIX 上用各自的套接字接口。
#ifdef _WIN32
using SocketHandle = SOCKET;
inline constexpr SocketHandle kInvalidSocket = INVALID_SOCKET;
inline void CloseSocket(SocketHandle s) { closesocket(s); }
inline bool SetNonBlocking(SocketHandle s) {
  u_long mode = 1;
  return ioctlsocket(s, FIONBIO, &mode) == 0;
}
inline int LastSocketError() { return WSAGetLastError(); }
inline bool IsWouldBlock(int error) { return error == WSAEWOULDBLOCK; }
// 返回 -1 表示连接失败，0 仍在连接，1 已可写。
inline int CheckConnect(SocketHandle s) {
  fd_set out, errors;
  FD_ZERO(&out);
  FD_ZERO(&errors);
  FD_SET(s, &out);
  FD_SET(s, &errors);
  timeval wait{};
  const int n = select(0, nullptr, &out, &errors, &wait);
  if (n < 0 || FD_ISSET(s, &errors)) return -1;
  return n ? 1 : 0;
}
inline bool ParseIpv4(const std::string& text, in_addr* out) {
  return InetPtonA(AF_INET, text.c_str(), out) == 1;
}
#else
using SocketHandle = int;
inline constexpr SocketHandle kInvalidSocket = -1;
inline void CloseSocket(SocketHandle s) { close(s); }
inline bool SetNonBlocking(SocketHandle s) {
  const int flags = fcntl(s, F_GETFL, 0);
  return flags >= 0 && fcntl(s, F_SETFL, flags | O_NONBLOCK) == 0;
}
inline int LastSocketError() { return errno; }
inline bool IsWouldBlock(int error) {
  return error == EAGAIN || error == EWOULDBLOCK || error == EINPROGRESS;
}
inline int CheckConnect(SocketHandle s) {
  fd_set out, errors;
  FD_ZERO(&out);
  FD_ZERO(&errors);
  FD_SET(s, &out);
  FD_SET(s, &errors);
  timeval wait{};
  const int n = select(s + 1, nullptr, &out, &errors, &wait);
  if (n < 0 || FD_ISSET(s, &errors)) return -1;
  if (!n) return 0;
  int error = 0;
  socklen_t size = sizeof(error);
  return getsockopt(s, SOL_SOCKET, SO_ERROR, &error, &size) || error ? -1 : 1;
}
inline bool ParseIpv4(const std::string& text, in_addr* out) {
  return inet_pton(AF_INET, text.c_str(), out) == 1;
}
#endif


// 仅在场景主线程轮询。一个房间只接收一名队友
class Room {
 public:
  explicit Room(uint16_t port = 37641) : port_(port) {
#ifdef _WIN32
    WSADATA data{};
    started_ = WSAStartup(MAKEWORD(2, 2), &data) == 0;
#else
    started_ = true;
#endif
    if (!started_) status_ = "网络初始化失败";
  }
  ~Room() {
    Close();
#ifdef _WIN32
    if (started_) WSACleanup();
#endif
  }
  Room(const Room&) = delete;
  Room& operator=(const Room&) = delete;

  bool idle() const { return state_ == State::kIdle; }
  bool online() const { return state_ == State::kOnline; }
  bool waiting() const { return waiting_; }
  bool can_act() const { return online() && silence_ < 8 && !waiting_; }
  uint32_t revision() const { return revision_; }
  int seat() const { return seat_; }
  const Game& match() const { return match_; }
  const std::string& status() const { return status_; }

  bool can_retry() const { return state_ == State::kClosed; }

  // 仅首次连接失败时允许修改地址，已建立的对局只能回原房间。
  bool can_edit_address() const {
    return can_retry() && seat_ == 1 && !established_ && !session_;
  }

  // 房主保留实际对局状态，断线时客端未送达的操作不计入结果。
  void Retry(const std::string& ip = {}) {
    if (!can_retry()) return;
    if (can_edit_address() && !ip.empty()) address_ = ip;
    pending_.clear();
    elapsed_ = pulse_ = silence_ = 0;
    input_.clear();
    waiting_ = false;
    state_ = State::kIdle;
    Open(seat_ == 0, address_);
  }

  void Open(bool host, const std::string& ip) {
    if (!started_ || !idle()) return;
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port_);
    if (!host && !ParseIpv4(ip, &addr.sin_addr)) {
      status_ = "请输入房主的 IPv4 地址";
      return;
    }
    seat_ = host ? 0 : 1;
    address_ = ip;
    socket_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (socket_ == kInvalidSocket || !SetNonBlocking(socket_)) {
      return Fail("无法创建套接字");
    }
    auto* address = reinterpret_cast<sockaddr*>(&addr);
    if (host) {
      // Windows SO_REUSEADDR can direct a join to a different game process.
#ifndef _WIN32
      int reuse = 1;
      setsockopt(socket_, SOL_SOCKET, SO_REUSEADDR,
                 reinterpret_cast<const char*>(&reuse), sizeof(reuse));
#endif
      if (bind(socket_, address, sizeof(addr)) || listen(socket_, 1)) {
        return Fail("无法建房，请检查端口 37641 是否被占用");
      }
      state_ = State::kListening;
      status_ = established_ ? "等待原队友自动重连" : "等待队友加入 · TCP 37641";
    } else {
      if (connect(socket_, address, sizeof(addr)) == 0) {
        Handshake();
      } else if (IsWouldBlock(LastSocketError())) {
        state_ = State::kConnecting;
        status_ = "正在连接房主";
      } else {
        Fail("连接失败，请检查地址和局域网");
      }
    }
  }

  // Only the host executes game rules. One outstanding request per guest.
  bool Act(char cmd) {
    if (!can_act()) return false;
    if (seat_ == 1) {
      pending_ += 'Q';
      Put(revision_);
      pending_ += static_cast<char>(match_.phase());
      pending_ += cmd;
      waiting_ = true;
      status_ = "等待房主确认";
      return Flush();
    }
    if (!match_.Apply(0, cmd)) {
      status_ = match_.Refusal(0);
      return false;
    }
    ++revision_;
    status_ = "已连接";
    Publish('S');
    return true;
  }

  bool SelectMap(const sandbox::MapDef& map) {
    if (seat_ || !online() || silence_ >= 8 || !match_.SelectMap(map)) return false;
    ++revision_;
    Publish('S');
    return true;
  }

  void Poll(float dt) {
    if (idle()) return;
    if (can_retry()) {
      if ((established_ || (seat_ && session_)) && (retry_delay_ -= dt) <= 0) Retry();
      return;
    }
    if (state_ == State::kListening) {
      SocketHandle peer = accept(socket_, nullptr, nullptr);
      if (peer == kInvalidSocket) {
        if (!IsWouldBlock(LastSocketError())) Fail("接收连接失败");
        return;
      }
      Close();
      socket_ = peer;
      if (!SetNonBlocking(socket_)) return Fail("连接初始化失败");
      Handshake();
    }
    if (state_ == State::kConnecting || state_ == State::kHello || state_ == State::kSync) {
      elapsed_ += dt;
      if (elapsed_ > (state_ == State::kSync ? 30 : 10)) {
        if (state_ == State::kConnecting) {
          return Fail("TCP 超时，请核对 IPv4、房主入站规则和网络隔离");
        }
        if (state_ == State::kHello) {
          return Fail("TCP 已接通，握手超时，请检查双方版本及游戏是否暂停");
        }
        return Fail("握手后未收到进度，请检查房主游戏状态");
      }
    }
    if (state_ == State::kConnecting) {
      const int ready = CheckConnect(socket_);
      if (ready < 0) return Fail("TCP 连接失败，请核对房主 IPv4、监听端口与入站规则");
      if (!ready) return;
      Handshake();
    }
    if (online()) {
      silence_ += dt;
      pulse_ += dt;
      if (silence_ >= 8) status_ = "网络不稳定，暂停操作";
      if (pulse_ >= 1) {
        pending_ += '.';
        pulse_ = 0;
      }
    }
    if (!Flush()) return;
    // Drain a bounded amount per frame. Preserve incomplete TCP frames.
    char buf[16384];
    for (int i = 0; i < 16; ++i) {
      int n = recv(socket_, buf, sizeof(buf), 0);
      if (n < 0 && IsWouldBlock(LastSocketError())) {
        if (online() && silence_ > 12) Fail("网络超时");
        return;
      }
      if (n <= 0) return Fail("连接中断");
      if (online() && silence_ >= 8) {
        status_ = waiting_ ? "等待房主确认" : "已连接";
      }
      silence_ = 0;
      input_.append(buf, n);
      while (Consume()) {}
      if (can_retry()) return;
    }
  }

 private:
  enum class State { kIdle, kListening, kConnecting, kHello, kSync, kOnline, kClosed };
  void Put(uint32_t n) {
    for (int i = 24; i >= 0; i -= 8) pending_ += static_cast<char>(n >> i);
  }
  uint32_t Get(size_t offset) const {
    uint32_t n = 0;
    for (int i = 0; i < 4; ++i)
      n = (n << 8) | static_cast<unsigned char>(input_[offset + i]);
    return n;
  }

  // S = unsolicited state, A/R = request accepted/rejected + current state.
  void Publish(char type) {
    try {
      auto bytes = ViewCodec::Encode(match_);
      if (pending_.size() > ViewCodec::kLimit) return Fail("发送积压");
      pending_ += type;
      Put(revision_);
      Put(static_cast<uint32_t>(bytes.size()));
      pending_ += bytes;
      Flush();  // 非阻塞发送，未写完的部分留到下一帧。
    } catch (const std::exception&) {
      Fail("房主状态无法编码");
    }
  }

  void Handshake() {
    // 操作与确认都是交互消息，避免小包等待上一次 TCP 确认。
    int enabled = 1;
    setsockopt(socket_, IPPROTO_TCP, TCP_NODELAY,
               reinterpret_cast<const char*>(&enabled), sizeof(enabled));
    elapsed_ = 0;
    state_ = State::kHello;
    status_ = "正在验证房间";
    if (!seat_) {
      if (!established_) {
        session_ = static_cast<uint32_t>(
            std::chrono::steady_clock::now().time_since_epoch().count()) | 1u;
        match_.SetSeed(session_);
      }
      pending_ = "H2";
      Put(session_);
    }
  }

  void Connected() {
    established_ = true;
    state_ = State::kOnline;
    status_ = "已连接";
  }

  bool Invalid(const char* why) {
    Fail(why);
    return false;
  }
  bool Consume() {
    if (input_.empty()) return false;
    char type = input_[0];
    if (state_ == State::kHello) {
      if (type != (seat_ ? 'H' : 'G') ||
          (input_.size() >= 2 && input_[1] != '2'))
        return Invalid("双方请更新至相同联机版本");
      if (input_.size() < 6) return false;
      uint32_t peer = Get(2);
      input_.erase(0, 6);
      if (seat_) {
        if (established_ && peer != session_) return Invalid("请连接原房间");
        pending_ = "G2";
        Put(established_ || session_ == peer ? session_ : 0);
        session_ = peer;
        state_ = State::kSync;
        elapsed_ = 0;
        status_ = "正在接收房主进度";
        if (!Flush()) return false;
      } else {
        if (peer != (established_ ? session_ : 0))
          return Invalid("等待原队友重新连接");
        Connected();
        Publish('S');
      }
      return !can_retry();
    }
    if (type == '.' && online()) {
      input_.erase(0, 1);
      return true;
    }
    if (!seat_) {
      if (type != 'Q') return Invalid("操作请求格式错误");
      if (input_.size() < 7) return false;
      const auto phase = match_.phase();
      // Independent ready/reward votes may arrive together; battle and
      // route indexes are valid only for the exact view that produced them.
      bool current = input_[5] == static_cast<char>(phase) &&
          (Get(1) == revision_ || phase == GamePhase::kLobby ||
           phase == GamePhase::kRewards || match_.finished());
      bool accepted = current && match_.Apply(1, input_[6]);
      input_.erase(0, 7);
      if (accepted) ++revision_;
      Publish(accepted ? 'A' : 'R');
      return !can_retry();
    }
    if (type != 'S' && !(waiting_ && (type == 'A' || type == 'R')))
      return Invalid("状态消息格式错误");
    if (input_.size() < 9) return false;
    const auto version = Get(1);
    const auto size = Get(5);
    if (!size || size > ViewCodec::kLimit || version < revision_)
      return Invalid("房间进度版本或长度异常");
    if (input_.size() < 9 + size) return false;
    if (!ViewCodec::Decode(input_.substr(9, size), match_))
      return Invalid("状态解析失败，请检查双方版本");
    input_.erase(0, 9 + size);
    revision_ = version;
    if (type != 'S') waiting_ = false;
    Connected();
    if (waiting_) status_ = "等待房主确认";
    if (type == 'R') status_ = "操作未生效，已同步房主进度";
    return true;
  }

  void Close() {
    if (socket_ != kInvalidSocket) CloseSocket(socket_);
    socket_ = kInvalidSocket;
  }
  void Fail(const char* why) {
    Close();
    state_ = State::kClosed;
    retry_delay_ = seat_ == 0 ? 0.25f : 2.f;
    status_ = why;
    if (established_ || (seat_ && session_)) status_ += "，自动重连中";
  }
  bool Flush() {
    if (pending_.empty()) return true;
    int n = static_cast<int>(
        send(socket_, pending_.data(), static_cast<int>(pending_.size()),
#ifdef MSG_NOSIGNAL
             MSG_NOSIGNAL
#else
             0
#endif
             ));
    if (n < 0 && IsWouldBlock(LastSocketError())) return true;
    if (n <= 0) {
      Fail("发送失败");
      return false;
    }
    pending_.erase(0, n);
    return true;
  }
  uint16_t port_;
  SocketHandle socket_ = kInvalidSocket;
  State state_ = State::kIdle;
  bool started_ = false;
  int seat_ = 0;
  uint32_t session_ = 0;
  uint32_t revision_ = 0;
  bool waiting_ = false;
  bool established_ = false;
  float retry_delay_ = 0;
  float silence_ = 0;
  float pulse_ = 0;
  float elapsed_ = 0;
  std::string address_, pending_, input_;
  std::string status_ = "房主创建房间，队友输入房主 IPv4 后加入";
  Game match_;
};

}  // namespace sts::coop
