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

#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <openssl/rand.h>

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

std::string LobbyCrypto::hmacSha256Hex(const std::string & key, const std::string & data)
{
	std::array<unsigned char, EVP_MAX_MD_SIZE> digest;
	unsigned int digestSize = 0;
	if(!HMAC(EVP_sha256(), key.data(), static_cast<int>(key.size()), reinterpret_cast<const unsigned char *>(data.data()), data.size(), digest.data(), &digestSize))
		throw std::runtime_error("Failed to compute HMAC-SHA256");
	return toHex(digest.data(), digestSize);
}

bool LobbyCrypto::constantTimeEquals(const std::string & left, const std::string & right)
{
	return left.size() == right.size() && CRYPTO_memcmp(left.data(), right.data(), left.size()) == 0;
}

std::string LobbyCrypto::randomHex(size_t bytes)
{
	std::vector<unsigned char> data(bytes);
	if(RAND_bytes(data.data(), static_cast<int>(data.size())) != 1)
		throw std::runtime_error("Failed to generate random bytes");
	return toHex(data.data(), data.size());
}

std::string LobbyCrypto::base64Encode(const std::string & data)
{
	std::string result(4 * ((data.size() + 2) / 3) + 1, '\0');
	int length = EVP_EncodeBlock(reinterpret_cast<unsigned char *>(result.data()), reinterpret_cast<const unsigned char *>(data.data()), static_cast<int>(data.size()));
	result.resize(length);
	return result;
}

std::optional<std::string> LobbyCrypto::base64Decode(const std::string & data)
{
	std::string input;
	for(char c : data)
		if(!std::isspace(static_cast<unsigned char>(c)))
			input += c;

	if(input.size() % 4 != 0)
		return std::nullopt;

	std::string result(3 * input.size() / 4 + 1, '\0');
	int length = EVP_DecodeBlock(reinterpret_cast<unsigned char *>(result.data()), reinterpret_cast<const unsigned char *>(input.data()), static_cast<int>(input.size()));
	if(length < 0)
		return std::nullopt;

	// EVP_DecodeBlock counts padding as decoded zero bytes
	size_t padding = input.size() - input.find_last_not_of('=') - 1;
	result.resize(length - std::min<size_t>(padding, 2));
	return result;
}
