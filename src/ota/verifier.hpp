#ifndef COMPANION_VERIFIER_HPP
#define COMPANION_VERIFIER_HPP

#include <string>

bool sha256_file(const std::string& path, unsigned char out[32]);
bool hex_equal_sha256(const std::string& hex_path, const unsigned char digest[32]);
bool ed25519_verify_file(const std::string& pubkey_path, const std::string& sig_path,
                         const unsigned char digest[32]);

#endif
