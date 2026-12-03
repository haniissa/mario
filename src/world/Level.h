#pragma once
//-------------------------------------------------------------
// @file Level.h -- loader for the .lvl files
// Format (whitespace seprated, order matters only for "grid"):
//  smb3level 1
// 	tileset smb3_grass
// 	size 176 39
// 	spawn 2 20
// 	background 175 249 240
//  solid 5,6,7, ...
//  grid
//  <width> integers per line, <height> Lines
//
// It is deliberately trivial to parse: the whoel reader is ">>" calls, so
// there is no JSON/YAML dependency and the files stay diffable in git
//----------------------------------------------------------------

#include <SDL2/SDL.h>
#include <string>
#include <vector>
#include "../core/Math.h"
#include "../world/TileMap.h"

namespace mario{
	struct Level {
		std::string tilesetName = "smb3_grass";
		std::string tilesetPath;  // resolved, without extension
		int tilesetColumns = 1;
		Vec2 spawnPixl{0.0F, 0.0F};  // top-left of the player, in world pixels
		SDL_Color background{124, 224, 212, 255};
		TileMap map;

		//Tile indices with gameplay meaning.
		std::vector<int> coinTiles;
		std::vector<int> questionTiles;
		std::vector<int> brickTiles;

		//Flagpole goal: the tile column it stands in and how many tiles tall
		// A height of 0 means "no goal in this level"
		int goalTileX = 0;
		int goalHeight = 0;

		///Path this level was loaded form, used to find an optional .spawn file
		std::string sourcePath;

		bool load(const std::string& path, std::string& error);

		bool isCoinTile(int tile) const;
		bool isQuestionTile(int tile) const;
		bool isBrickTile(int tile) const;

		int widthTiles() const {return map.columns();}
		int heightTiles() const {return map.rows();}
	};
} //namespace mario
