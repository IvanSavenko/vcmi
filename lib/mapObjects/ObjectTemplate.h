/*
 * ObjectTemplate.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

#include "../GameConstants.h"
#include "../int3.h"
#include "../filesystem/ResourcePath.h"
#include "../serializer/Serializeable.h"
#include "CompoundMapObjectID.h"

#include <boost/container/flat_set.hpp>

class CBinaryReader;
class CLegacyConfigParser;
class JsonNode;
class IIdentifierResolver;
class ISimpleResourceLoader;
class int3;

class DLL_LINKAGE ObjectTemplate : public SerializeableValue
{
	enum EBlockMapBits
	{
		VISIBLE = 1,
		VISITABLE = 2,
		BLOCKED = 4
	};

	struct Tile
	{
		/// uses EBlockMapBits enum as flags
		ui8 flags = 0;
		/// see getDrawLayerAt
		ui8 drawLayer = 0;
	};

	/// tiles that are covered by this object, row by row starting from bottom-right corner, `width` tiles per row
	std::vector<Tile> tiles;
	/// list of terrains on which this object can be placed
	boost::container::flat_set<TerrainId> allowedTerrains;

	/// or, allow placing object on any terrain
	bool anyLandTerrain;

	void afterLoadFixup();

public:
	/// H3 ID/subID of this object
	MapObjectID id;
	MapObjectSubID subid;

	/// print priority, objects with higher priority will be print first, below everything else
	si32 printPriority;
	/// animation file that should be used to display object
	AnimationPath animationFile;

	/// string ID, equals to def base name for h3m files (lower case, no extension) or specified in mod data
	std::string stringID;

	inline ui32 getWidth() const
	{
		return width;
	};

	inline ui32 getHeight() const
	{ 
		return height;
	};

	void setSize(ui32 width, ui32 height);

	inline bool isVisitable() const
	{
		return visitable;
	};

	// Checks object used tiles
	// Position is relative to bottom-right corner of the object, can not be negative
	bool isWithin(si32 X, si32 Y) const;
	bool isVisitableAt(si32 X, si32 Y) const;
	bool isVisibleAt(si32 X, si32 Y) const;
	bool isBlockedAt(si32 X, si32 Y) const;

	/// Layer in which the cell is drawn, position is relative to bottom-right corner like above
	/// Objects drawn at higher layer cover the ones on lower layer: 0 - below everything, 1-254 - regular objects, 255 - above everything
	ui8 getDrawLayerAt(si32 X, si32 Y) const;

	/// Animation file to show this object in map editor, empty if editor uses the regular one
	AnimationPath getEditorAnimationFile() const;

	inline const std::vector<int3> & getBlockedOffsets() const
	{
		return blockedOffsets;
	};

	inline int3 getBlockMapOffset() const
	{
		return blockMapOffset; 
	}

	inline int3 getTopVisibleOffset() const
	{
		return topVisibleOffset;
	}

	inline int3 getVisitableOffset() const
	{
		//logGlobal->warn("Warning: getVisitableOffset called on non-visitable obj!");
		return visitableOffset;
	};

	inline bool canBePlacedAtAnyTerrain() const
	{
		return anyLandTerrain;
	};

	int getTotalAllowedTerrains() const;

	// Checks if object can be placed on specific terrain
	bool canBePlacedAt(TerrainId terrain) const;

	/// Returns number of completely empty rows & columns in template
	/// Such as shifted wandering monster def's from hota, or Portal of Glory dwelling from H3
	/// object must be visitable
	int3 getCornerOffset() const;

	CompoundMapObjectID getCompoundID() const;

	void setEditorAnimationFile(const AnimationPath & path);

	ObjectTemplate();

	void readTxt(CLegacyConfigParser & parser, const ISimpleResourceLoader & filesystem);
	void readMsk(const ISimpleResourceLoader & filesystem);
	void readMap(CBinaryReader & reader);
	void readJson(const JsonNode & node, IIdentifierResolver & resolver, bool withTerrain = true);
	void writeJson(JsonNode & node, bool withTerrain = true) const;

	bool operator==(const ObjectTemplate& ot) const { return (id == ot.id && subid == ot.subid); }

private:
	/// map editor only animation file, kept out of line since almost no templates have one
	std::shared_ptr<const AnimationPath> editorAnimationFile;

	ui32 width;
	ui32 height;
	bool visitable;

	/// sorted, in the same order as an std::set would keep them
	std::vector<int3> blockedOffsets;
	int3 blockMapOffset;
	int3 visitableOffset;
	int3 topVisibleOffset;

	Tile & tileAt(si32 X, si32 Y);
	const Tile & tileAt(si32 X, si32 Y) const;

	void recalculate();

	void calculateVisitable();
	void calculateBlockedOffsets();
	void calculateBlockMapOffset();
	void calculateVisitableOffset();
	void calculateTopVisibleOffset();
	void calculateDrawLayers();

public:
	// layout of serialized data is the one of former std::vector<std::vector<ui8>> usedTiles, std::set<TerrainId> allowedTerrains
	// and plain AnimationPath editorAnimationFile
	template <typename Handler> void serialize(Handler &h)
	{
		if constexpr(Handler::saving)
		{
			h & height;
			for(ui32 y = 0; y < height; ++y)
			{
				h & width;
				for(ui32 x = 0; x < width; ++x)
					h & tileAt(x, y).flags;
			}
			h & static_cast<uint32_t>(allowedTerrains.size());
			for(const auto & terrain : allowedTerrains)
				h & terrain;
		}
		else
		{
			std::vector<std::vector<ui8>> loadedTiles;
			std::set<TerrainId> loadedTerrains;
			h & loadedTiles;
			h & loadedTerrains;

			tiles.clear();
			width = 0;
			height = 0;
			ui32 loadedWidth = 0;
			for(const auto & row : loadedTiles)
				loadedWidth = std::max<ui32>(loadedWidth, row.size());
			setSize(loadedWidth, loadedTiles.size());
			for(size_t y = 0; y < loadedTiles.size(); ++y)
				for(size_t x = 0; x < loadedTiles[y].size(); ++x)
					tileAt(x, y).flags = loadedTiles[y][x];
			allowedTerrains = boost::container::flat_set<TerrainId>(loadedTerrains.begin(), loadedTerrains.end());
		}

		h & anyLandTerrain;
		h & animationFile;
		h & stringID;
		h & id;
		subid.serializeIdentifier(h, id);
		h & printPriority;
		if (!h.hasFeature(Handler::Version::VISITABLE_FROM_TOP_IN_OBJECT_TYPE))
		{
			ui8 visitDir = 0;
			h & visitDir;
		}

		if constexpr(Handler::saving)
		{
			h & getEditorAnimationFile();
		}
		else
		{
			AnimationPath loadedEditorAnimation;
			h & loadedEditorAnimation;
			setEditorAnimationFile(loadedEditorAnimation);
			recalculate();
		}
	}
};

