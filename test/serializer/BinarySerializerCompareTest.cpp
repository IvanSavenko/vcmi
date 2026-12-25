/*
 * BinarySerializerCompareTest.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"

#include "../../lib/serializer/BinarySerializer.h"

namespace
{
struct CompareTestData
{
	int32_t first = 1;
	std::string text = "some text";
	std::vector<int32_t> values = {1, 2, 300000};

	template<typename Handler> void serialize(Handler & h)
	{
		h & first;
		h & text;
		h & values;
	}
};

std::vector<std::byte> serializeData(const CompareTestData & data)
{
	BinarySerializer serializer;
	serializer & data;
	return serializer.extractBuffer();
}

std::optional<size_t> findMismatch(const CompareTestData & data, const std::vector<std::byte> & reference)
{
	std::optional<size_t> result;
	BinarySerializer serializer;
	serializer.compareWith(reference, [&](size_t offset)
	{
		EXPECT_FALSE(result.has_value());
		result = offset;
	});
	serializer & data;
	return result;
}
}

TEST(BinarySerializerCompareTest, identicalDataHasNoMismatch)
{
	CompareTestData data;
	EXPECT_FALSE(findMismatch(data, serializeData(data)).has_value());
}

TEST(BinarySerializerCompareTest, reportsFirstDifferentByte)
{
	CompareTestData data;
	const auto reference = serializeData(data);
	data.values[2] = 300001;

	// value of last element is the last written data, encoded integer stores its lowest bits first
	const auto mismatch = findMismatch(data, reference);
	ASSERT_TRUE(mismatch.has_value());
	EXPECT_EQ(reference.size() - 3, *mismatch);
}

TEST(BinarySerializerCompareTest, reportsDataPastEndOfReference)
{
	CompareTestData data;
	const auto reference = serializeData(data);
	data.values.push_back(5);

	// size of vector differs - it is written right before 5 bytes of its elements
	const auto mismatch = findMismatch(data, reference);
	ASSERT_TRUE(mismatch.has_value());
	EXPECT_EQ(reference.size() - 5 - 1, *mismatch);
}
