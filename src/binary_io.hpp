#pragma once

// Building blocks of the binary file formats. Files use the native byte order.

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <span>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

namespace routing::binary {

using Magic = std::array<char, 8>;
// Reads back differently on a machine with the other byte order.
inline constexpr std::uint32_t kByteOrderMark = 0x01020304;

template <typename T>
void write_value(std::ofstream& out, const T& value) {
  static_assert(std::is_trivially_copyable_v<T>);
  out.write(reinterpret_cast<const char*>(&value), sizeof(T));
}

template <typename T>
void write_array(std::ofstream& out, std::span<const T> values) {
  static_assert(std::is_trivially_copyable_v<T>);
  write_value(out, static_cast<std::uint64_t>(values.size()));
  out.write(reinterpret_cast<const char*>(values.data()),
            static_cast<std::streamsize>(values.size_bytes()));
}

class Input {
 public:
  explicit Input(const std::filesystem::path& file)
      : name_(file.string()), in_(file, std::ios::binary) {
    std::error_code error;
    remaining_ = std::filesystem::file_size(file, error);
    if (error || !in_) fail("cannot open file");
  }

  [[noreturn]] void fail(const std::string& reason) const {
    throw std::runtime_error(name_ + ": " + reason);
  }

  template <typename T>
  T value() {
    static_assert(std::is_trivially_copyable_v<T>);
    T result{};
    read(&result, sizeof(T));
    return result;
  }

  template <typename T>
  std::vector<T> array() {
    static_assert(std::is_trivially_copyable_v<T>);
    const auto size = value<std::uint64_t>();
    // Check before allocating, so a corrupt size cannot exhaust memory.
    if (size > remaining_ / sizeof(T)) fail("file is truncated or corrupt");
    std::vector<T> result(static_cast<std::size_t>(size));
    read(result.data(), size * sizeof(T));
    return result;
  }

  void expect_header(const Magic& magic, std::uint32_t version) {
    if (value<Magic>() != magic) fail("wrong file type");
    if (value<std::uint32_t>() != version) fail("unsupported file version");
    if (value<std::uint32_t>() != kByteOrderMark) fail("wrong byte order");
  }

  void expect_end() const {
    if (remaining_ != 0) fail("unexpected data at end of file");
  }

 private:
  void read(void* destination, std::uint64_t bytes) {
    if (bytes > remaining_) fail("file is truncated or corrupt");
    if (bytes == 0) return;
    if (!in_.read(static_cast<char*>(destination),
                  static_cast<std::streamsize>(bytes))) {
      fail("read error");
    }
    remaining_ -= bytes;
  }

  std::string name_;
  std::ifstream in_;
  std::uint64_t remaining_ = 0;
};

inline std::ofstream create(const std::filesystem::path& file, const Magic& magic,
                            std::uint32_t version) {
  std::ofstream out(file, std::ios::binary | std::ios::trunc);
  if (!out) throw std::runtime_error(file.string() + ": cannot create file");
  write_value(out, magic);
  write_value(out, version);
  write_value(out, kByteOrderMark);
  return out;
}

inline void finish(std::ofstream& out, const std::filesystem::path& file) {
  out.close();
  if (!out) throw std::runtime_error(file.string() + ": write failed");
}

}  // namespace routing::binary
