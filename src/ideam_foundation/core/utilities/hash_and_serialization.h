#pragma once

/**
 * @file hash_and_serialization.h
 * @brief Deterministic hashing, integrity checksums, and endian-safe POD serialization.
 *
 * Consolidates foundation hashing and binary POD serialization helpers used by
 * reflection selectors, save-game snapshots, and hardware-agnostic `IdeamNetworking`
 * wire schemas (never transmitting raw padded arena memory across peers).
 *
 * @note Layer: Pure C++26 (`ideam_foundation/core/utilities`), zero `godot-cpp` dependencies.
 * @note Thread-safety: All free functions are stateless and reentrant; `BinaryPodWriter`
 *       and `BinaryPodReader` are lightweight stack cursors over caller-owned spans.
 */

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string_view>
#include <type_traits>

namespace ideam::core {

// ============================================================================
// Deterministic Hashing (FNV-1a 32/64 & Reflection Symbol Hash)
// ============================================================================

/**
 * @brief Computes a deterministic 32-bit FNV-1a hash over a byte span.
 * @param p_bytes Input bytes.
 * @return 32-bit FNV-1a digest.
 */
[[nodiscard]] constexpr uint32_t hash_fnv1a_32(std::span<const uint8_t> p_bytes) noexcept {
    uint32_t h = 2166136261u;
    for (uint8_t b : p_bytes) {
        h ^= b;
        h *= 16777619u;
    }
    return h;
}

/**
 * @brief Computes a deterministic 32-bit FNV-1a hash over a string view.
 * @param p_str Input string.
 * @return 32-bit FNV-1a digest.
 */
[[nodiscard]] constexpr uint32_t hash_fnv1a_32(std::string_view p_str) noexcept {
    uint32_t h = 2166136261u;
    for (char c : p_str) {
        h ^= static_cast<uint8_t>(c);
        h *= 16777619u;
    }
    return h;
}

/**
 * @brief Computes a deterministic 64-bit FNV-1a hash over a byte span.
 * @param p_bytes Input bytes.
 * @return 64-bit FNV-1a digest.
 */
[[nodiscard]] constexpr uint64_t hash_fnv1a_64(std::span<const uint8_t> p_bytes) noexcept {
    uint64_t h = 14695981039346656037ULL;
    for (uint8_t b : p_bytes) {
        h ^= b;
        h *= 1099511628211ULL;
    }
    return h;
}

/**
 * @brief Computes a deterministic 64-bit FNV-1a hash over a string view.
 * @param p_str Input string.
 * @return 64-bit FNV-1a digest.
 */
[[nodiscard]] constexpr uint64_t hash_fnv1a_64(std::string_view p_str) noexcept {
    uint64_t h = 14695981039346656037ULL;
    for (char c : p_str) {
        h ^= static_cast<uint8_t>(c);
        h *= 1099511628211ULL;
    }
    return h;
}

/**
 * @brief Computes a 32-bit FNV-1a hash for Godot reflection symbols (classes, nodes, properties).
 *
 * Empty strings deterministically hash to `0u` (reserved as the wildcard / unconstrained selector).
 * Non-empty strings that collide with `0u` are remapped to `1u` so non-empty hashes never alias wildcard.
 *
 * @param p_str Reflection symbol name.
 * @return `0u` for empty strings; otherwise a non-zero 32-bit hash.
 */
[[nodiscard]] constexpr uint32_t hash_reflection_symbol(std::string_view p_str) noexcept {
    if (p_str.empty()) {
        return 0u;
    }
    const uint32_t h = hash_fnv1a_32(p_str);
    return (h == 0u) ? 1u : h;
}

/**
 * @brief Computes an IEEE 802.3 CRC-32 checksum over raw bytes for save/packet integrity verification.
 * @param p_bytes Input byte span.
 * @param p_seed Optional running CRC-32 state (default `0u` for fresh buffer).
 * @return Finalized 32-bit CRC checksum.
 */
[[nodiscard]] constexpr uint32_t crc32_ieee(std::span<const uint8_t> p_bytes, uint32_t p_seed = 0u) noexcept {
    uint32_t crc = ~p_seed;
    for (uint8_t b : p_bytes) {
        crc ^= static_cast<uint32_t>(b);
        for (int bit = 0; bit < 8; ++bit) {
            const uint32_t mask = static_cast<uint32_t>(-static_cast<int32_t>(crc & 1u));
            crc = (crc >> 1u) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

// ============================================================================
// Canonical Little-Endian Binary POD Cursor (Zero-Allocation)
// ============================================================================

namespace detail {

template <typename T>
[[nodiscard]] constexpr T to_little_endian(T p_val) noexcept {
    static_assert(std::is_integral_v<T>, "Endian conversion requires an integral type.");
    if constexpr (std::endian::native == std::endian::big && sizeof(T) > 1) {
        return std::byteswap(p_val);
    } else {
        return p_val;
    }
}

} // namespace detail

/**
 * @brief Zero-allocation bounds-checked binary writer emitting canonical little-endian primitives.
 *
 * Designed for deterministic save-file chunks and hardware-agnostic network wire packets.
 */
class BinaryPodWriter {
private:
    std::span<uint8_t> buffer_{};
    size_t cursor_ = 0;

public:
    /**
     * @brief Constructs a writer over a caller-owned byte buffer.
     * @param p_buffer Destination byte span.
     */
    constexpr explicit BinaryPodWriter(std::span<uint8_t> p_buffer) noexcept : buffer_(p_buffer) {}

    [[nodiscard]] constexpr size_t bytes_written() const noexcept { return cursor_; }
    [[nodiscard]] constexpr size_t bytes_remaining() const noexcept { return buffer_.size() - cursor_; }
    [[nodiscard]] constexpr std::span<const uint8_t> written_span() const noexcept {
        return buffer_.first(cursor_);
    }

    /**
     * @brief Writes raw bytes into the destination span.
     * @param p_bytes Source bytes to copy.
     * @return `true` on success; `false` if insufficient capacity remains (buffer left unchanged).
     */
    [[nodiscard]] inline bool write_bytes(std::span<const uint8_t> p_bytes) noexcept {
        if (p_bytes.size() > bytes_remaining()) {
            return false;
        }
        if (!p_bytes.empty()) {
            std::memcpy(buffer_.data() + cursor_, p_bytes.data(), p_bytes.size());
            cursor_ += p_bytes.size();
        }
        return true;
    }

    /**
     * @brief Writes an integral or IEEE-754 floating-point scalar in canonical little-endian byte order.
     * @tparam T Integral or floating-point type (`sizeof(T)` in `{1, 2, 4, 8}`).
     * @param p_value Scalar value to serialize.
     * @return `true` on success; `false` if insufficient space remains.
     */
    template <typename T>
        requires(std::is_integral_v<T> || std::is_floating_point_v<T>)
    [[nodiscard]] inline bool write_scalar(T p_value) noexcept {
        if (sizeof(T) > bytes_remaining()) {
            return false;
        }
        if constexpr (std::is_floating_point_v<T>) {
            static_assert(sizeof(T) == 4 || sizeof(T) == 8, "Only 32-bit and 64-bit IEEE-754 floats supported.");
            using UInt = std::conditional_t<sizeof(T) == 4, uint32_t, uint64_t>;
            const UInt bits = detail::to_little_endian(std::bit_cast<UInt>(p_value));
            std::memcpy(buffer_.data() + cursor_, &bits, sizeof(bits));
        } else {
            const T le_val = detail::to_little_endian(p_value);
            std::memcpy(buffer_.data() + cursor_, &le_val, sizeof(le_val));
        }
        cursor_ += sizeof(T);
        return true;
    }

    /**
     * @brief Writes a trivially copyable POD struct verbatim (for same-architecture local snapshots).
     * @warning Do not use raw POD dumps for cross-architecture network packets if `T` contains padding;
     *          serialize fields explicitly with `write_scalar` instead.
     */
    template <typename T>
        requires(std::is_trivially_copyable_v<T>)
    [[nodiscard]] inline bool write_pod_raw(const T &p_pod) noexcept {
        if (sizeof(T) > bytes_remaining()) {
            return false;
        }
        std::memcpy(buffer_.data() + cursor_, &p_pod, sizeof(T));
        cursor_ += sizeof(T);
        return true;
    }
};

/**
 * @brief Zero-allocation bounds-checked binary reader for canonical little-endian streams.
 */
class BinaryPodReader {
private:
    std::span<const uint8_t> buffer_{};
    size_t cursor_ = 0;

public:
    /**
     * @brief Constructs a reader over a caller-owned byte buffer.
     * @param p_buffer Source byte span.
     */
    constexpr explicit BinaryPodReader(std::span<const uint8_t> p_buffer) noexcept : buffer_(p_buffer) {}

    [[nodiscard]] constexpr size_t bytes_read() const noexcept { return cursor_; }
    [[nodiscard]] constexpr size_t bytes_remaining() const noexcept { return buffer_.size() - cursor_; }

    /**
     * @brief Reads `r_out.size()` raw bytes from the stream.
     * @param r_out Destination span.
     * @return `true` on success; `false` if fewer bytes remain than requested.
     */
    [[nodiscard]] inline bool read_bytes(std::span<uint8_t> r_out) noexcept {
        if (r_out.size() > bytes_remaining()) {
            return false;
        }
        if (!r_out.empty()) {
            std::memcpy(r_out.data(), buffer_.data() + cursor_, r_out.size());
            cursor_ += r_out.size();
        }
        return true;
    }

    /**
     * @brief Reads an integral or IEEE-754 floating-point scalar from canonical little-endian byte order.
     * @tparam T Integral or floating-point type (`sizeof(T)` in `{1, 2, 4, 8}`).
     * @param r_value Output scalar reference.
     * @return `true` on success; `false` if fewer bytes remain than `sizeof(T)`.
     */
    template <typename T>
        requires(std::is_integral_v<T> || std::is_floating_point_v<T>)
    [[nodiscard]] inline bool read_scalar(T &r_value) noexcept {
        if (sizeof(T) > bytes_remaining()) {
            return false;
        }
        if constexpr (std::is_floating_point_v<T>) {
            static_assert(sizeof(T) == 4 || sizeof(T) == 8, "Only 32-bit and 64-bit IEEE-754 floats supported.");
            using UInt = std::conditional_t<sizeof(T) == 4, uint32_t, uint64_t>;
            UInt bits = 0;
            std::memcpy(&bits, buffer_.data() + cursor_, sizeof(bits));
            r_value = std::bit_cast<T>(detail::to_little_endian(bits));
        } else {
            T le_val{};
            std::memcpy(&le_val, buffer_.data() + cursor_, sizeof(le_val));
            r_value = detail::to_little_endian(le_val);
        }
        cursor_ += sizeof(T);
        return true;
    }

    /**
     * @brief Reads a trivially copyable POD struct verbatim (for same-architecture local snapshots).
     */
    template <typename T>
        requires(std::is_trivially_copyable_v<T>)
    [[nodiscard]] inline bool read_pod_raw(T &r_pod) noexcept {
        if (sizeof(T) > bytes_remaining()) {
            return false;
        }
        std::memcpy(&r_pod, buffer_.data() + cursor_, sizeof(T));
        cursor_ += sizeof(T);
        return true;
    }
};

} // namespace ideam::core
