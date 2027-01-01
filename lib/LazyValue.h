/*
 * LazyValue.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

/// Value that takes memory only once it was changed. For large members that keep their default state in most objects.
/// Not synchronized: edit() needs the same protection as a write to a plain member.
template<typename T>
class LazyValue
{
	std::unique_ptr<T> value;

	bool isDefault() const
	{
		if constexpr(requires(const T & v) { v.empty(); })
			return value->empty();
		else
			return *value == T();
	}

public:
	LazyValue() = default;
	LazyValue(LazyValue &&) noexcept = default;
	LazyValue & operator=(LazyValue &&) noexcept = default;

	LazyValue(const LazyValue & other)
		: value(other.value ? std::make_unique<T>(*other.value) : nullptr)
	{
	}

	LazyValue & operator=(const LazyValue & other)
	{
		if(this != &other)
			value = other.value ? std::make_unique<T>(*other.value) : nullptr;
		return *this;
	}

	LazyValue & operator=(const T & other)
	{
		edit() = other;
		return *this;
	}

	const T & get() const
	{
		static const T defaultValue;
		return value ? *value : defaultValue;
	}

	const T & operator*() const { return get(); }
	const T * operator->() const { return &get(); }

	/// Gives write access, allocates the value on first use
	T & edit()
	{
		if(!value)
			value = std::make_unique<T>();
		return *value;
	}

	void reset()
	{
		value.reset();
	}

	/// Frees the value if it is equal to the default one
	void trim()
	{
		if(value && isDefault())
			reset();
	}

	template<typename Handler>
	void serialize(Handler & h)
	{
		if constexpr(Handler::saving)
		{
			h & get();
		}
		else
		{
			h & edit();
			trim();
		}
	}
};
