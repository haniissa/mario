#pragma once

//--------------------------------------------------------------------
// @file World.h  -- owns the level, the entities, the camera and the game state
//
// Entities never reach into each other directly, When a Goomba needs to award
// points, or a block needs to spawn a coin, it calls a method on World. That
// keeps all the mutable gaome state in one place and makes the entity classes
// pure behaviour
//
// Update order each frame
//  1. player input + physics
//  2. every other entity
//  3. player-vs-entity resolution
//  4. coin tile pickup
//  5. cull dead /  fallen entities
//  6. camera follow
//

#include <SDL2/SDL.h>

#include <SDL2/SDL_render.h>
#include <memory>
#include <string>
#include <unordered_set>
#include <vector>

#include "../core/Camera.h"
#include "../core/Input.h"
#include "../core/Sfx.h"
#include "../entity/Entity.h"
#include "../gfx/SpriteAtlas.h"
#include "../gfx/tileset.h"
#include "../world/Level.h"

namespace mario {
	class Audio;
	class Player;

	enum class GameState {Playing, Dying, LevelComplete, GameOver};

	class World{
		public:
			bool load(SDL_Renderer* renderer, const std::string& levelPath, std::string& error);

			///load a different level while keeping score, coins and lives, Used when
			/// advancing after clearing a level
			bool loadNext(SDL_Renderer* renderer, const std::string& levelPath, std::string& error);

			///Reset entities, timers and the player back to the level's spawn point.
			void restart();

			///Override the spawn column (in tiles) . Pass -1 to use the level's spawn point
			///spawn point. handy for inspecting a specific part of a lang level
			void setSpawnTileX(int tileX) {spawnTileX_ = tileX;}

			/// Ture once the flagpole celebration has finished and caller should
			/// move on the next level
			bool pendingAdvance() const {return pendingAdvance_;}
			void clearPendingAdvance() {pendingAdvance_ = false;}

			///Optional sound output. Entities call playSfx() rather than touching the
			///mixer, so nothing here braks when audio is unavailable.
			void setAudio(Audio& audio){audio_ = &audio;}
			void playSfx(Sfx sfx) const;

			void update(float dt, const Input& input);
			void draw(SDL_Renderer* renderer);

			//----------------read-only access for entities------------------
			const Level& level() const {return level_;}
			const TileMap& map() const {return level_.map;}
			const SpriteAtlas& atlas() const {return atlas_;}
			const Camera& camera() const {return camera_;}
			Player* player() const {return player_;}

			///The logical screen size the game renders into.
			static constexpr float kViewWidth = 400.0F;
			static constexpr float kViewHeight = 224.0f;

			//-------------gameplay events-----------
			void add(std::unique_ptr<Entity> entity);
			const std::vector<std::unique_ptr<Entity>>& entities() const {return entities_;}

			//------------------gameplay events
			void addScore(int amount, const Vec2& worldPass);
			void collectCoin();
			void addLife(){++lives_;}
			void bumpBlockFromBelow(int tileX, int tileY);
			void damagePlayer();
			void killPlayer();
			void shake(float amount);

			///Encode a tile position into a single integer, for the used-block set
			int tileKey(int x, int y) const {return y * level_.map.columns() + x;}
			bool isBlockUsed(int x, int y) const {
				return usedBlocks_.count(tileKey(x,  y)) != 0;
			}
			///-------------------HUD / state---------------
			int score() const {return score_;}
			int coinCount() const {return coins_;}
			int lives() const {return lives_;}
			float timeLeft() const  {return timeLeft_;}
			GameState state() const {return state_;}
			bool showDebug() const {return debug_; }
			void toggleDebug() {debug_ = !debug_;}
			const std::string& levelLabel() const {return  levelLabel_;}

		private:
			bool loadLevel(SDL_Renderer* renderer, const std::string& levelPath, std::string& error);
			void updatePlayer(float dt, const Input& input);
			void resolvePlayerEntityCollisions();
			void collectCoinTiles();
			void updateCamera(float dt);
			void cullDeadEntities();
			void applyPending();
			void populateEnemies();
			void loadSpawnFile();

			///Flagpole goal
			void beginLevelComplete();
			void updateLevelComplete(float dt);
			void checkGoalTouch();
			void drawGoal(SDL_Renderer* renderer)const;

			void drawBackground(SDL_Renderer* renderer)const;
			void drawTiles(SDL_Renderer* renderer) const;
			void drawEntityDebug(SDL_Renderer* renderer)const;

			Level level_;
			Tileset tileset_;
			SpriteAtlas atlas_;
			Camera camera_;

			std::vector<std::unique_ptr<Entity>> entities_;
			std::vector<std::unique_ptr<Entity>> pending_;
			Player* player_{nullptr};

			std::unordered_set<int> usedBlocks_;

			Audio* audio_ = nullptr;

			int score_ = 0;
			int coins_ = 0;
			int lives_ = 3;
			float timeLeft_ = 400.0F;
			float stateTimer_ = 0.0F;
			float shakeAmount_ = 0.0F;
			float enemySpawnBudget_ = 0.0F;
			int spawnTileX_ = -1;

			//------------------flagpole goal-----------------
			int goalTileX_ = 0;
			int goalHeight_ = 0;
			float goalBaseY_ = 0.0F; // world Y of the ground the pole stands on
			float flagSlide_ = 0.0F; // 0 = flag at the top, 1 = at the bottom
			bool goalReached_ = false;
			bool pendingAdvance_ = false;
			GameState state_ = GameState::Playing;
			bool debug_ = false;
			std::string levelLabel_ = "1-1";
	};
}// namespace mario
