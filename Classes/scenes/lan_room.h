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
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#endif
#include <chrono>
#include <string>
#include "coop/coop_game.h"
#include "sandbox/map_library.h"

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
  return n ? 1 : 0;
}
inline bool ParseIpv4(const std::string& text, in_addr* out) {
  return inet_pton(AF_INET, text.c_str(), out) == 1;
}
#endif


// 仅在场景主线程轮询。一个房间只接收一名队友
class Room {
 public:
  Room() {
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
  int seat() const { return seat_; }
  const Game& match() const { return match_; }
  const std::string& status() const { return status_; }

  bool can_retry() const { return state_ == State::kClosed; }

  // 房主保留已接受的指令，断线时客端未送达的操作不计入结果。
  void Retry() {
    if (!can_retry()) return;
    pending_.clear();
    elapsed_ = pulse_ = silence_ = 0;
    received_ = 0;
    peer_seed_ = 0;
    replay_.reset();
    replay_seat_ = -1;
    map_rx_ = map_to_replay_ = false;
    map_len_ = map_len_bytes_ = 0;
    map_text_.clear();
    request_ = 0;
    state_ = State::kIdle;
    Open(seat_ == 0, address_);
  }

  void Open(bool host, const std::string& ip) {
    if (!started_ || !idle()) return;
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(37641);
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
      // Linux 上 TIME_WAIT 会阻止立即重绑监听端口，Windows 上同样允许复用。
      int reuse = 1;
      setsockopt(socket_, SOL_SOCKET, SO_REUSEADDR,
                 reinterpret_cast<const char*>(&reuse), sizeof(reuse));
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

  // 房主直接执行。队友返回 true 仅表示请求已发送，确认后才落地。
  bool Act(char cmd) {
    if (!online() || (match_.finished() && cmd != 'N')) return false;
    if (silence_ >= 8) return false;
    if (seat_ == 1) {
      // TCP 保序，每次只允许一个未确认请求。断线后只重放房主记录。
      if (request_ || !cmd || cmd == '.' || cmd == 'M') return false;
      request_ = cmd;
      pending_ += cmd;
      status_ = "等待房主确认";
      return Flush();
    }
    if (!match_.Apply(seat_, cmd)) {
      status_ = match_.Refusal(seat_);
      return false;
    }
    Record(seat_, cmd);
    pending_ += cmd;
    status_ = "已连接";
    Flush();
    return true;
  }

  // 房主选好沙盒地图后同步给客端（同时写入操作记录，断线重放会再执行一次）。
  bool SelectMap(const sandbox::MapDef& map) {
    if (seat_ != 0 || !online() || silence_ >= 8 ||
        match_.phase() != GamePhase::kMapSelect) {
      return false;
    }
    const std::string text = sandbox::MapLibrary::SerializeMap(map);
    if (text.empty() || text.size() > 65535) return false;
    if (!match_.SelectMap(map)) return false;
    std::string frame = "M";
    frame += static_cast<char>((text.size() >> 8) & 255);
    frame += static_cast<char>(text.size() & 255);
    frame += text;
    journal_ += frame;
    pending_ += frame;
    status_ = "已连接";
    Flush();
    return true;
  }

  void Poll(float dt) {
    if (idle()) return;
    if (can_retry()) {
      if (established_ && (retry_delay_ -= dt) <= 0) Retry();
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
    if (state_ == State::kConnecting || state_ == State::kHello || state_ == State::kReplay) {
      elapsed_ += dt;
      if (elapsed_ > (state_ == State::kReplay ? 30 : 10)) return Fail("连接超时，请检查 IP 和防火墙");
    }
    if (state_ == State::kConnecting) {
      const int ready = CheckConnect(socket_);
      if (ready < 0) return Fail("连接失败，请先建房");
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
    // 每条指令固定一字节，TCP 合并发送时也逐条处理
    char buf[1024];
    const int n = recv(socket_, buf, sizeof(buf), 0);
    if (n < 0 && IsWouldBlock(LastSocketError())) {
      // 先读已到达的心跳，避免窗口恢复后因一次大 dt 误判。
      if (online() && silence_ > 12) {
        Fail("网络超时");
      }
      return;
    }
    if (n <= 0) return Fail("连接中断");
    if (online() && silence_ >= 8) status_ = "已连接";
    if (state_ == State::kReplay) elapsed_ = 0;
    silence_ = 0;
    for (int i = 0; i < n; ++i) {
      if (!online()) {
        ReadHandshake(buf[i]);
        if (can_retry()) return;
        continue;
      }
      // 地图消息（M + 长度 + 文本）里的字节不按指令解释。
      if (seat_ == 0 && buf[i] == 'M') return Fail("非法地图消息");
      if (map_rx_ || buf[i] == 'M') {
        if (!FeedMapByte(buf[i], false)) return;
        continue;
      }
      if (buf[i] == '.') continue;
      // '+' 和 '-' 与房主动作共用有序流，确保双方以相同顺序执行。
      if (seat_ == 0) {
        const bool accepted = match_.Apply(1, buf[i]);
        if (accepted) Record(1, buf[i]);
        pending_ += accepted ? '+' : '-';
        continue;
      }
      if (buf[i] == '+' || buf[i] == '-') {
        if (!request_) return Fail("收到意外确认");
        const char cmd = request_;
        request_ = 0;
        if (buf[i] == '+' && !match_.Apply(1, cmd)) return Fail("进度不一致");
        status_ = buf[i] == '+' ? "已连接" : "操作未生效，请重试";
        continue;
      }
      if (!match_.Apply(0, buf[i])) {
        return Fail("收到无效操作，已停止本局");
      }
      status_ = "已连接";
    }
  }

 private:
  enum class State { kIdle, kListening, kConnecting, kHello, kReplay, kOnline, kClosed };
  void Record(int seat, char cmd) {
    if (seat_ != 0) return;
    // 指令记录为两字节（座位在前）；地图消息以 'M' 开头的整段文本记录。
    journal_ += static_cast<char>('0' + seat);
    journal_ += cmd;
  }

  // 读取地图消息：'M' + 2 字节大端长度 + MapLibrary::SerializeMap 文本。
  bool FeedMapByte(char byte, bool to_replay) {
    if (!map_rx_) {
      map_rx_ = true;
      map_len_ = 0;
      map_len_bytes_ = 0;
      map_text_.clear();
      map_to_replay_ = to_replay;
      return true;
    }
    if (map_len_bytes_ < 2) {
      map_len_ = (map_len_ << 8) | static_cast<unsigned char>(byte);
      if (++map_len_bytes_ == 2 && map_len_ == 0) {
        Fail("地图数据无效");
        return false;
      }
      return true;
    }
    map_text_ += byte;
    if (map_text_.size() < map_len_) return true;
    map_rx_ = false;
    sandbox::MapLibrary library;
    if (!sandbox::MapLibrary::Parse(map_text_, &library) ||
        library.maps().empty()) {
      Fail("地图数据无效");
      return false;
    }
    const bool ok = map_to_replay_
                        ? (replay_ != nullptr &&
                           replay_->SelectMap(library.maps().front()))
                        : match_.SelectMap(library.maps().front());
    if (!ok) {
      Fail(map_to_replay_ ? "恢复记录不一致" : "地图选择失败");
      return false;
    }
    return true;
  }

  void SendSeed() {
    for (int shift = 24; shift >= 0; shift -= 8) {
      pending_ += static_cast<char>((seed_ >> shift) & 255);
    }
  }

  void Handshake() {
    elapsed_ = 0;
    state_ = State::kHello;
    if (seat_ == 0) {
      if (established_) {
        pending_ = "?";
      } else {
        seed_ = static_cast<unsigned int>(
            std::chrono::steady_clock::now().time_since_epoch().count());
        match_.SetSeed(seed_);
        pending_ = "V";
        SendSeed();
      }
    }
    status_ = "等待对方确认";
  }

  void Connected() {
    established_ = true;
    state_ = State::kOnline;
    status_ = "已连接";
  }

  void ReadHandshake(char byte) {
    if (state_ == State::kReplay) {
      if (seat_ == 0) {
        if (byte != 'v') return Fail("恢复确认失败");
      } else {
        // 客端在临时对局中重放，全部通过才替换原画面。
        if (map_rx_ || (replay_seat_ < 0 && byte == 'M')) {
          if (!FeedMapByte(byte, true)) return;
          return;
        }
        if (replay_seat_ < 0) {
          if (byte == '0' || byte == '1') {
            replay_seat_ = byte - '0';
            return;
          }
          if (byte != '|') return Fail("恢复记录格式错误");
          match_ = std::move(*replay_);
          replay_.reset();
          pending_ += 'v';
        } else {
          if (!replay_->Apply(replay_seat_, byte)) return Fail("恢复记录不一致");
          replay_seat_ = -1;
          return;
        }
      }
      return Connected();
    }
    if (established_) {
      if (seat_ == 1) {
        if (byte != '?') return Fail("请连接原房间");
        pending_ += 'K';
        SendSeed();
        replay_ = std::make_unique<Game>();
        replay_->SetSeed(seed_);
        replay_seat_ = -1;
      } else {
        if (!received_) {
          if (byte != 'K') return Fail("请原队友使用重新连接");
          ++received_;
          return;
        }
        peer_seed_ = (peer_seed_ << 8) | static_cast<unsigned char>(byte);
        if (++received_ < 5) return;
        if (peer_seed_ != seed_) return Fail("房间不匹配，请原队友重连");
        pending_ += journal_;
        pending_ += '|';
      }
      elapsed_ = 0;
      state_ = State::kReplay;
      status_ = "正在恢复对局";
      return;
    }
    if (seat_ == 0) {
      if (byte != 'v') return Fail("请双方使用相同版本");
    } else {
      if (!received_) {
        if (byte != 'V') return Fail("请使用相同版本，续玩请留在原房间");
        ++received_;
        return;
      }
      seed_ = (seed_ << 8) | static_cast<unsigned char>(byte);
      if (++received_ < 5) return;
      match_.SetSeed(seed_);
      pending_ += 'v';
    }
    Connected();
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
    if (established_) status_ += "，自动重连中";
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
  SocketHandle socket_ = kInvalidSocket;
  State state_ = State::kIdle;
  bool started_ = false;
  int seat_ = 0;
  int received_ = 0;
  unsigned int seed_ = 0;
  char request_ = 0;
  float retry_delay_ = 0;
  float silence_ = 0;
  float pulse_ = 0;
  float elapsed_ = 0;
  std::string pending_;
  std::string status_ = "房主创建房间，队友输入房主 IPv4 后加入";
  bool established_ = false;
  unsigned int peer_seed_ = 0;
  int replay_seat_ = -1;
  bool map_rx_ = false;
  int map_len_bytes_ = 0;
  std::size_t map_len_ = 0;
  std::string map_text_;
  bool map_to_replay_ = false;
  std::string address_;
  std::string journal_;
  std::unique_ptr<Game> replay_;
  Game match_;
};

}  // namespace sts::coop
