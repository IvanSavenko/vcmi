/*
 * Serializeable.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

// Tag class that acts as base for all classes that can be serialized by pointer
class Serializeable
{
public:
    virtual ~Serializeable() = default;
};

/// Tag for immutable data that objects share only to save memory, such as bonus limiters or object templates.
/// Serialized by content on every use, since a loaded game holds copies where the live one shares objects of game library
class SerializeableValue : public Serializeable
{
};
