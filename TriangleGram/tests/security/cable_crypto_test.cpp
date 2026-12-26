#include "webauthn/cable_core.h"
#include <openssl/evp.h>
#include <cstdio>
#include <algorithm>
#include <stdexcept>

using namespace Platform::WebAuthn::Cable;

void Check(bool value) {
    if (!value) throw std::runtime_error("caBLE crypto regression");
}

int main() {
    try {
        const auto key = Bytes(22, 0x0b);
        auto salt = Bytes();
        for (int i = 0; i != 13; ++i) salt.push_back(i);
        auto info = Bytes();
        for (int i = 0; i != 10; ++i) info.push_back(0xf0 + i);
        auto result = std::array<uint8_t, 42>();
        Check(HkdfSha256(result.data(), result.size(), key, salt, info));
        constexpr uint8_t expected[] = {0x3c,0xb2,0x5f,0x25,0xfa,0xac,0xd5,0x7a,0x90,0x43,0x4f,0x64,0xd0,0x36,0x2f,0x2a,0x2d,0x2d,0x0a,0x90,0xcf,0x1a,0x5a,0x4c,0x5d,0xb0,0x2d,0x56,0xec,0xc4,0xc5,0xbf,0x34,0x00,0x72,0x08,0xd5,0xb8,0x87,0x18,0x58,0x65};
        Check(std::equal(result.begin(), result.end(), expected));
        Noise noise;
        noise.init(Noise::HandshakeType::KNpsk0);
        const auto originalHash = noise.handshakeHash();
        Check(EVP_set_default_properties(nullptr, "provider=trianglegram_missing_provider") == 1);
        result.fill(0xaa);
        Check(!HkdfSha256(result.data(), result.size(), key, salt, info));
        Check(std::all_of(result.begin(), result.end(), [](uint8_t value) { return value == 0; }));
        Check(!Derive<32>(key, salt, DerivedValueType::Psk));
        Check(!noise.mixKey(key));
        Check(!noise.mixKeyAndHash(key));
        Check(noise.handshakeHash() == originalHash);
        Check(!noise.trafficKeys());
        Check(EVP_set_default_properties(nullptr, "") == 1);
        Check(noise.mixKey(key));
        Check(noise.trafficKeys().has_value());
        std::puts("PASS HKDF RFC 5869 vector and unavailable-provider failure propagation");
    } catch (const std::exception &e) {
        std::fprintf(stderr, "%s\n", e.what());
        return 1;
    }
}
