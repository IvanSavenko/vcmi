/*
 * SerializeableValueTest.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"

#include "../../lib/serializer/CMemorySerializer.h"

namespace
{
struct TestValue : public SerializeableValue
{
	int32_t value = 0;

	template<typename Handler> void serialize(Handler & h)
	{
		h & value;
	}
};

struct TestHolder
{
	std::shared_ptr<const TestValue> first;
	std::shared_ptr<const TestValue> second;

	template<typename Handler> void serialize(Handler & h)
	{
		h & first;
		h & second;
	}
};

std::vector<std::byte> serializeHolder(const TestHolder & holder)
{
	CMemorySerializer serializer;
	serializer.oser & holder;
	return serializer.extractBuffer();
}
}

TEST(SerializeableValueTest, sharingDoesNotAffectSerializedData)
{
	TestHolder shared;
	shared.first = std::make_shared<TestValue>();
	shared.second = shared.first;

	TestHolder copies;
	copies.first = std::make_shared<TestValue>();
	copies.second = std::make_shared<TestValue>();

	EXPECT_EQ(serializeHolder(shared), serializeHolder(copies));
}

TEST(SerializeableValueTest, sharedValueIsLoadedAsCopies)
{
	TestHolder shared;
	auto value = std::make_shared<TestValue>();
	value->value = 42;
	shared.first = value;
	shared.second = value;

	CMemorySerializer loader(serializeHolder(shared));
	TestHolder loaded;
	loader.iser & loaded;

	ASSERT_TRUE(loaded.first && loaded.second);
	EXPECT_NE(loaded.first, loaded.second);
	EXPECT_EQ(42, loaded.first->value);
	EXPECT_EQ(42, loaded.second->value);
	EXPECT_TRUE(loader.isFullyRead());
}
