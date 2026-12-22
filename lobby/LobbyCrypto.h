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
}
