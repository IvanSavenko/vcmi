/*
 * BinarySerializerTest.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"

#include "../../lib/LazyValue.h"
#include "../../lib/serializer/BinaryDeserializer.h"
#include "../../lib/serializer/BinarySerializer.h"
#include "../../lib/texts/MetaString.h"

namespace
{

class BufferReader final : public IBinaryReader
{
public:
	std::vector<std::byte> buffer;
	size_t position = 0;

	int read(std::byte * data, unsigned size) override
	{
		if(position + size > buffer.size())
			throw std::runtime_error("End of buffer");
		std::copy_n(buffer.begin() + position, size, data);
		position += size;
		return size;
	}
};

class BinarySerializerTest : public ::testing::Test
{
protected:
	BinarySerializer serializer;
	BufferReader reader;
	BinaryDeserializer deserializer{&reader};

	void SetUp() override
	{
		deserializer.version = ESerializationVersion::CURRENT;
	}

	/// Sends value the same way as network connection does
	template<typename T>
	T transfer(const T & value)
	{
		serializer.clear();
		serializer & value;
		reader.buffer = serializer.getBuffer();
		reader.position = 0;
		serializer.clear();

		T result;
		deserializer & result;
		EXPECT_EQ(reader.position, reader.buffer.size());
		deserializer.clear();
		return result;
	}
};

}

/// Sender forgets its strings after a large pack, while receiver keeps all of them
TEST_F(BinarySerializerTest, repeatedStringsAreReadAfterLargePack)
{
	const std::vector<std::string> small = {"alpha", "beta", "alpha"};
	const std::vector<std::string> mixed = {"beta", "gamma", "string 7", "gamma", "alpha"};
	std::vector<std::string> large;
	for(int i = 0; i < 20000; ++i)
		large.push_back("string " + std::to_string(i));

	EXPECT_EQ(transfer(small), small);
	EXPECT_EQ(transfer(large), large);
	EXPECT_EQ(transfer(mixed), mixed);
	EXPECT_EQ(transfer(small), small);
	EXPECT_EQ(transfer(large), large);
	EXPECT_EQ(transfer(mixed), mixed);
}

TEST_F(BinarySerializerTest, metaStringIsRestored)
{
	MetaString text = MetaString::createFromTextID("core.genrltxt.1");
	text.appendNumber(5);

	EXPECT_EQ(transfer(text), text);
	EXPECT_TRUE(transfer(MetaString()).empty());

	MetaString copy = text;
	copy.appendRawString("more");
	EXPECT_FALSE(copy == text);
	copy.clear();
	EXPECT_EQ(copy, MetaString());
}

TEST(LazyValueTest, unchangedValueIsDefaultAndCopiesAreIndependent)
{
	LazyValue<std::string> value;
	EXPECT_TRUE(value->empty());

	value.edit() = "first";
	LazyValue<std::string> copy = value;
	copy.edit() = "second";
	EXPECT_EQ(*value, "first");
	EXPECT_EQ(*copy, "second");

	value = copy;
	EXPECT_EQ(*value, "second");
	value.reset();
	EXPECT_TRUE(value->empty());
	EXPECT_EQ(*copy, "second");
}
