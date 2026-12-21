// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.
#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <chrono>
#include <string>
#include "coop_match.h"
#pragma comment(lib, "Ws2_32.lib")

namespace sts::coop {

// 仅在场景主线程轮询。一个房间只接收一名队友
class Room {
 public:
  Room() {
    WSADATA data{};
    started_ = WSAStartup(MAKEWORD(2, 2), &data) == 0;
    if (!started_) status_ = "网络初始化失败";
  }
  ~Room() {
    Close();
    if (started_) WSACleanup();
  }
  Room(const Room&) = delete;
  Room& operator=(const Room&) = delete;

  bool idle() const { return state_ == State::kIdle; }
  bool online() const { return state_ == State::kOnline; }
  int seat() const { return seat_; }
  const Match& match() const { return match_; }
  const std::string& status() const { return status_; }

  void Open(bool host, const std::string& ip) {
    if (!started_ || !idle()) return;
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(37641);
    if (!host && InetPtonA(AF_INET, ip.c_str(), &addr.sin_addr) != 1) {
      status_ = "请输入房主的 IPv4 地址";
      return;
    }
    seat_ = host ? 0 : 1;
    socket_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (socket_ == INVALID_SOCKET || !NonBlocking(socket_)) {
      return Fail("无法创建套接字");
    }
    auto* address = reinterpret_cast<sockaddr*>(&addr);
    if (host) {
      if (bind(socket_, address, sizeof(addr)) || listen(socket_, 1)) {
        return Fail("无法建房，请检查端口 37641 是否被占用");
      }
      state_ = State::kListening;
      status_ = "等待队友加入 · TCP 37641";
    } else {
      if (connect(socket_, address, sizeof(addr)) == 0) {
        Handshake();
      } else if (WSAGetLastError() == WSAEWOULDBLOCK) {
        state_ = State::kConnecting;
        status_ = "正在连接房主";
      } else {
        Fail("连接失败，请检查地址和局域网");
      }
    }
  }

  void Act(char cmd) {
    if (!online() || (match_.finished() && cmd != 'N')) return;
    if (!match_.Apply(seat_, cmd)) {
      status_ = "操作无效，请检查回合、手牌和能量";
      return;
    }
    pending_ += cmd;
    status_ = "已连接";
    Flush();
  }

  void Poll(float dt) {
    if (idle() || state_ == State::kClosed) return;
    if (state_ == State::kListening) {
      SOCKET peer = accept(socket_, nullptr, nullptr);
      if (peer == INVALID_SOCKET) {
        if (WSAGetLastError() != WSAEWOULDBLOCK) Fail("接收连接失败");
        return;
      }
      Close();
      socket_ = peer;
      if (!NonBlocking(socket_)) return Fail("连接初始化失败");
      Handshake();
    }
    if (state_ == State::kConnecting || state_ == State::kHello) {
      elapsed_ += dt;
      if (elapsed_ > 10) return Fail("连接超时，请检查 IP 和防火墙");
    }
    if (state_ == State::kConnecting) {
      fd_set out, errors;
      FD_ZERO(&out);
      FD_ZERO(&errors);
      FD_SET(socket_, &out);
      FD_SET(socket_, &errors);
      timeval wait{};
      int n = select(0, nullptr, &out, &errors, &wait);
      if (n < 0 || FD_ISSET(socket_, &errors)) return Fail("连接失败，请先建房");
      if (!n) return;
      Handshake();
    }
    if (!Flush()) return;
    // 每条指令固定一字节，TCP 合并发送时也逐条处理
    char buf[32];
    const int n = recv(socket_, buf, sizeof(buf), 0);
    if (n < 0 && WSAGetLastError() == WSAEWOULDBLOCK) return;
    if (n <= 0) return Fail("对方已断开，请返回主菜单重新建房");
    for (int i = 0; i < n; ++i) {
      if (state_ == State::kHello) {
        if (seat_ == 0) {
          if (buf[i] != 'Z') return Fail("请双方使用相同版本");
        } else {
          if (received_ == 0 && buf[i] != 'T') return Fail("请双方使用相同版本");
          if (received_ > 0) {
            seed_ = (seed_ << 8) | static_cast<unsigned char>(buf[i]);
          }
          if (++received_ < 5) continue;
          match_.SetSeed(seed_);
          pending_ += 'Z';
        }
        state_ = State::kOnline;
      } else if (!match_.Apply(1 - seat_, buf[i])) {
        return Fail("收到无效操作，已停止本局");
      }
      status_ = "已连接";
    }
  }

 private:
  enum class State { kIdle, kListening, kConnecting, kHello, kOnline, kClosed };
  static bool NonBlocking(SOCKET s) {
    u_long mode = 1;
    return ioctlsocket(s, FIONBIO, &mode) == 0;
  }
  void Handshake() {
    state_ = State::kHello;
    if (seat_ == 0) {
      seed_ = static_cast<unsigned int>(
          std::chrono::steady_clock::now().time_since_epoch().count());
      match_.SetSeed(seed_);
      // T 后四字节按高位优先发送，接收时允许跨多次 recv
      pending_ = "T";
      for (int shift = 24; shift >= 0; shift -= 8) {
        pending_ += static_cast<char>((seed_ >> shift) & 255);
      }
    }
    status_ = "等待对方确认";
  }
  void Close() {
    if (socket_ != INVALID_SOCKET) closesocket(socket_);
    socket_ = INVALID_SOCKET;
  }
  void Fail(const char* why) {
    Close();
    state_ = State::kClosed;
    status_ = why;
  }
  bool Flush() {
    if (pending_.empty()) return true;
    int n = send(socket_, pending_.data(), static_cast<int>(pending_.size()), 0);
    if (n < 0 && WSAGetLastError() == WSAEWOULDBLOCK) return true;
    if (n <= 0) {
      Fail("发送失败，请重新进入房间");
      return false;
    }
    pending_.erase(0, n);
    return true;
  }
  SOCKET socket_ = INVALID_SOCKET;
  State state_ = State::kIdle;
  bool started_ = false;
  int seat_ = 0;
  int received_ = 0;
  unsigned int seed_ = 0;
  float elapsed_ = 0;
  std::string pending_;
  std::string status_ = "房主创建房间，队友输入房主 IPv4 后加入";
  Match match_;
};

}  // namespace sts::coop
