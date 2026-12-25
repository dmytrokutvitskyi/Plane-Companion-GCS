#include "verifier.hpp"
#include <cstdio>
#include <fstream>
#include <iterator>
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <vector>

bool sha256_file(const std::string& path, unsigned char out[32]) {
    std::ifstream in(path, std::ios::binary);
    if (!in || out == nullptr) {
        return false;
    }
    EVP_MD_CTX* ctx = EVP_MD_CTX_new();
    if (ctx == nullptr || EVP_DigestInit_ex(ctx, EVP_sha256(), nullptr) != 1) {
        EVP_MD_CTX_free(ctx);
        return false;
    }
    char buf[4096];
    while (in) {
        in.read(buf, sizeof(buf));
        std::streamsize n = in.gcount();
        if (n > 0 && EVP_DigestUpdate(ctx, buf, static_cast<size_t>(n)) != 1) {
            EVP_MD_CTX_free(ctx);
            return false;
        }
    }
    unsigned int len = 0;
    int ok = EVP_DigestFinal_ex(ctx, out, &len);
    EVP_MD_CTX_free(ctx);
    return ok == 1 && len == 32u;
}

static int hex_nibble(char c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

bool hex_equal_sha256(const std::string& hex_path, const unsigned char digest[32]) {
    std::ifstream in(hex_path);
    std::string hex;
    unsigned char decoded[32];

    if (digest == nullptr) {
        return false;
    }
    in >> hex;
    if (hex.size() != 64u) {
        return false;
    }
    for (size_t i = 0; i < 32u; ++i) {
        int hi = hex_nibble(hex[i * 2u]);
        int lo = hex_nibble(hex[i * 2u + 1u]);
        if (hi < 0 || lo < 0) {
            return false;
        }
        decoded[i] = static_cast<unsigned char>((hi << 4) | lo);
    }
    return CRYPTO_memcmp(decoded, digest, 32) == 0;
}

bool ed25519_verify_file(const std::string& pubkey_path, const std::string& sig_path,
                         const unsigned char digest[32]) {
    FILE* fp = std::fopen(pubkey_path.c_str(), "r");
    if (fp == nullptr || digest == nullptr) {
        if (fp != nullptr) {
            std::fclose(fp);
        }
        return false;
    }
    EVP_PKEY* pkey = PEM_read_PUBKEY(fp, nullptr, nullptr, nullptr);
    std::fclose(fp);
    if (pkey == nullptr) {
        return false;
    }

    std::ifstream sig_in(sig_path, std::ios::binary);
    std::vector<unsigned char> sig((std::istreambuf_iterator<char>(sig_in)),
                                   std::istreambuf_iterator<char>());
    EVP_MD_CTX* ctx = EVP_MD_CTX_new();
    bool ok = false;
    if (!sig.empty() && ctx != nullptr &&
        EVP_DigestVerifyInit(ctx, nullptr, nullptr, nullptr, pkey) == 1 &&
        EVP_DigestVerify(ctx, sig.data(), sig.size(), digest, 32) == 1) {
        ok = true;
    }
    EVP_MD_CTX_free(ctx);
    EVP_PKEY_free(pkey);
    return ok;
}
