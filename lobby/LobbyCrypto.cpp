/*
 * LobbyCrypto.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"
#include "LobbyCrypto.h"

#include <openssl/evp.h>

static std::string toHex(const unsigned char * data, size_t size)
{
	static constexpr std::string_view digits = "0123456789abcdef";
	std::string result;
	for(size_t i = 0; i < size; ++i)
	{
		result += digits[data[i] >> 4];
		result += digits[data[i] & 0xf];
	}
	return result;
}

std::string LobbyCrypto::sha256Hex(const std::string & data)
{
	std::array<unsigned char, EVP_MAX_MD_SIZE> digest;
	unsigned int digestSize = 0;
	if(!EVP_Digest(data.data(), data.size(), digest.data(), &digestSize, EVP_sha256(), nullptr))
		throw std::runtime_error("Failed to compute SHA-256 digest");
	return toHex(digest.data(), digestSize);
}
