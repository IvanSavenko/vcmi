/*
 * LobbyCrypto.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

/// Cryptographic primitives used by lobby, implemented via OpenSSL
namespace LobbyCrypto
{
/// Lowercase hex encoding of SHA-256 digest of data
std::string sha256Hex(const std::string & data);

/// Lowercase hex encoding of HMAC-SHA256 of data
std::string hmacSha256Hex(const std::string & key, const std::string & data);

/// Comparison that takes the same time regardless of where strings differ
bool constantTimeEquals(const std::string & left, const std::string & right);

/// Lowercase hex encoding of cryptographically secure random bytes
std::string randomHex(size_t bytes);

std::string base64Encode(const std::string & data);
/// Ignores whitespace in input. Returns nullopt if input is not valid base64
std::optional<std::string> base64Decode(const std::string & data);
}
