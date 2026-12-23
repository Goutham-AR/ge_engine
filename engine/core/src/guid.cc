#include "gengine/core/guid.hh"

#include <array>
#include <random>

namespace ge {
    namespace {
        constexpr u64 kFnvPrime = 0x100000001b3ULL;
        constexpr u64 kFnvOffsetA = 0xcbf29ce484222325ULL;  // the standard FNV-1a 64 offset basis
        constexpr u64 kFnvOffsetB = 0x84222325cbf29ce4ULL;  // a second basis for the other half

        void fnv1a(u64& hash, u64 value, u32 bytes) {
            for (u32 i = 0; i < bytes; ++i) {
                hash ^= (value >> (8U * i)) & 0xffU;
                hash *= kFnvPrime;
            }
        }

        void fnv1a(u64& hash, std::string_view text) {
            for (const char c : text) {
                hash ^= static_cast<unsigned char>(c);
                hash *= kFnvPrime;
            }
        }

        int hex_value(char c) {
            if (c >= '0' && c <= '9') {
                return c - '0';
            }
            if (c >= 'a' && c <= 'f') {
                return c - 'a' + 10;
            }
            return -1;
        }
    }  // namespace

    Guid Guid::generate() {
        thread_local std::mt19937_64 engine{[] {
            std::random_device device;
            std::seed_seq seed{device(), device(), device(), device(), device(), device(), device(), device()};
            return std::mt19937_64{seed};
        }()};
        Guid guid;
        while (!guid.valid()) {
            guid = Guid{engine(), engine()};
        }
        return guid;
    }

    std::string to_string(const Guid& guid) {
        static constexpr std::array<char, 16> kDigits{'0', '1', '2', '3', '4', '5', '6', '7',
                                                      '8', '9', 'a', 'b', 'c', 'd', 'e', 'f'};
        std::string text(32, '0');
        for (std::size_t i = 0; i < 16; ++i) {
            const std::size_t shift = 60U - 4U * i;
            text[i] = kDigits[(guid.hi >> shift) & 0xfU];
            text[i + 16U] = kDigits[(guid.lo >> shift) & 0xfU];
        }
        return text;
    }

    std::optional<Guid> parse_guid(std::string_view text) {
        if (text.size() != 32) {
            return std::nullopt;
        }
        Guid guid;
        for (std::size_t i = 0; i < 32; ++i) {
            const int value = hex_value(text[i]);
            if (value < 0) {
                return std::nullopt;
            }
            u64& half = i < 16 ? guid.hi : guid.lo;
            half = (half << 4U) | static_cast<u64>(value);
        }
        return guid;
    }

    Guid derive_guid(const Guid& parent, std::string_view kind, u32 index) {
        Guid out{kFnvOffsetA, kFnvOffsetB};
        for (u64* half : {&out.hi, &out.lo}) {
            fnv1a(*half, parent.hi, 8);
            fnv1a(*half, parent.lo, 8);
            fnv1a(*half, kind);
            fnv1a(*half, index, 4);
        }
        if (!out.valid()) {
            out.lo = 1;  // astronomically unlikely; keep derived Guids non-null
        }
        return out;
    }
}  // namespace ge
