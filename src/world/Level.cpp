#include "../world/Level.h"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace mario{
	namespace {
		///Strip the filename off a path, leaving "asseets/levels/"
		std::string parentDirectory(const std::string& path){
			const std::size_t slash = path.find_last_of("/\\");
			return slash ==  std::string::npos ? std::string() : path.substr(0, slash + 1);
		}

		///Parse "12, 34, 56" into  {12, 34, 56}.
		std::vector<int> parseIntList(const std::string& list){
			std::vector<int> out;
			std::stringstream stream(list);
			std::string item;
			while(std::getline(stream, item, ',')){
				if(!item.empty()){
					out.push_back(std::stoi(item));
				}
			}
			return out;
		}
		bool contains(const std::vector<int>& list, int value){
			return std::find(list.begin(), list.end(), value) != list.end();
		}
	} // namespace

	bool Level::isCoinTile(int tile) const {return contains(coinTiles, tile);}
	bool Level::isQuestionTile(int tile) const {return contains(questionTiles, tile);}
	bool Level::isBrickTile(int tile) const {return contains(brickTiles, tile);}

	bool Level::load(const std::string& path, std::string& error){
		std::ifstream file(path);
		if(!file){
			error = "could not open level '" + path + "'";
			return false;
		}
		sourcePath = path;

		std::string magic;
		int version = 0;
		file >> magic >> version;
		if(magic != "smb3level"){
			error = "'" + path + "' is not a smb3level file (magic was '" + magic + "')";
			return false;
		}
		if(version != 1){
			error = "unsupported level version " + std::to_string(version);
			return false;
		}
		int columns = 0;
		int rows = 0;
		int spawnX = 0;
		int spawnY = 0;
		std::vector<int> solidTiles;

		std::string keyword;
		bool sawGrid = false;

		while(file >> keyword){
			if(keyword == "tileset"){
				file >> tilesetName;
			}else if(keyword == "columns"){
				file >> tilesetColumns;
			}else if(keyword == "size"){
				file >> columns >> rows;
			}else if(keyword == "spawn"){
				file >> spawnX >> spawnY;
			}else if(keyword == "background"){
				int r = 0, g = 0, b = 0;
				file >> r >> g >> b;
				background = SDL_Color{static_cast<Uint8>(r),
					static_cast<Uint8>(g), static_cast<Uint8>(b), 255};
			}else if(keyword == "solid"){
				std::string list;
				file >> list;
				solidTiles = parseIntList(list);
			}else if (keyword == "coins"){
				std::string list;
				file >> list;
				coinTiles = parseIntList(list);
			}else if(keyword == "question"){
				std::string list;
				file >> list;
				questionTiles = parseIntList(list);
			}else if(keyword == "bricks"){
				std::string list;
				file >> list;
				brickTiles = parseIntList(list);
			}else if(keyword == "goal"){
				file >> goalTileX >> goalHeight;
			}else if (keyword == "grid"){
				sawGrid = true;
				break;
			}else{
				//Unknow key: skip the rest of the line so future additions to the
				// format do not break older builds
				std::string ignored;
				std::getline(file, ignored);
			}
		}
		if(!sawGrid){
			error = "'" + path + "' has no grid section";
			return false;
		}
		if(columns <=0 or rows <= 0){
			error = "'" + path + "' has an invalid size";
			return false;
		}
		if(tilesetColumns <= 0){
			error = "'" + path + "' is missing a valid 'columns' field";
			return false;
		}
		//The grid needs a solid-flag table sized to the larges tile index used,
		// so find that building the map
		std::vector<int> grid(static_cast<std::size_t>(columns) * static_cast<std::size_t>(rows), -1);
		int maxTile = 0;
		for(int y{}; y < rows; ++y){
			for(int x{}; x < columns; ++x){
				int value = -1;
				if(!(file >> value)){
					error = "unexpected and of grid in '" + path + "' at row" +
						std::to_string(y);
					return false;
				}
				grid[static_cast<std::size_t>(y * columns + x)] = value;
				maxTile = std::max(maxTile, value);
			}
		}
	map.rest(columns, rows, maxTile + 1);
	for(int y{}; y < rows; ++y){
		for(int x{}; x < columns; ++x){
			map.set(x, y, grid[static_cast<std::size_t>(y * columns + x)]);
		}
	}
	for(int tile: solidTiles){
		map.setSolid(tile, true);
	}
	spawnPixl = Vec2(static_cast<float>(spawnX * TileMap::kTileSize),
		static_cast<float>(spawnY * TileMap::kTileSize));

	//levels reference their atlas by bare name; reslove it relative to the
	//level directory's sibling "tilesets" folder.
	const std::string dir = parentDirectory(path);
	tilesetPath = dir + "../tilesets/" + tilesetName;

	return true;
	}
} // namespace mario
