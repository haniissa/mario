#include "../game/World.h"

#include <SDL2/SDL_render.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>


//files
#include "../core/Audio.h"
#include "../entity/Effects.h"
#include "../entity/Enemies.h"
#include "../entity/Pickups.h"
#include "../entity/Player.h"
#include "world/TileMap.h"


namespace mario{
	namespace  {
		//The step length comes from the display, so this is a safety net rather than
		//the usual value: 400px/s (terminal falling speed) * 1/30s =13px, which is
		// still inside one 16px tile. A longer step could let something tunnel though
		// the floor, so anything slower than 30fps is simulated in slowed-down time
		constexpr float kMaxFrameTime = 1.0F / 30.0F;
		constexpr float kTimeLimit = 400.0F;
		constexpr float kDeathPause = 2.2F;

		/// "assets/levels/grass-1-.lvl" -> 1-1
		std::string labelFromPath(const std::string& path){
			std::string name = path;
			const std::size_t slash = name.find_last_of("/\\");
			if(slash != std::string::npos){
				name = name.substr(slash + 1);
			}
			const std::size_t dot = name.find_last_of('.');
			if(dot != std::string::npos){
				name = name.substr(0, dot);
			}
			const std::size_t dash = name.find('-');
			if(dash != std::string::npos){
				name = name.substr(dash + 1);
			}
			return name;
		}
		///Everything is resolved relative to the level file rather than working
		///directory, so the game runs correctly no mater where it is launched from
		std::string parentDirectory(const std::string& path){
			const std::size_t slash = path.find_last_of("/\\");
			return slash == std::string::npos ? std::string() : path.substr(0, slash + 1);
		}
	}//namespace

	//================================================
	// Loading
	//================================================

	bool World::load(SDL_Renderer* renderer, const std::string& levelPath, std::string& error){
		//A fresh game: clear the run statistics, then load
		score_ = 0;
		coins_ = 0;
		lives_ = 3;
		return loadLevel(renderer, levelPath, error);
	}
	bool World::loadNext(SDL_Renderer* renderer, const std::string& levelPath, std::string& error){
		// Carrying score/coins/lives across levels is what makes it a game rather
		// than a set of disconnected stages.
		return loadLevel(renderer, levelPath, error);
	}

	bool World::loadLevel(SDL_Renderer* renderer, const std::string& levelPath, std::string& error){
			if(!level_.load(levelPath, error)){
				return false;
			}
			if(!tileset_.load(renderer, level_.tilesetPath, level_.tilesetColumns, error)){
				return false;
			}
			//Actors live beside the tilesets, so derive their path from the level too
			const std::string atlasPrefix = parentDirectory(levelPath) + "../sprites/actors";
			if(!atlas_.load(renderer, atlasPrefix, error)){
				return false;
			}
			levelLabel_ = labelFromPath(levelPath);

			camera_.setViewport(kViewWidth, kViewHeight);
			//Bound the camera to the part of the level that actually has terrain, so
			//the player never stares at the empty padding under the stage.
			const float contentBottom =
				static_cast<float>(level_.map.lastSolidRow() + 1) * TileMap::kTileSize;
			camera_.setLevelBounds(level_.map.widthPx(), std::max(contentBottom, kViewHeight));

			restart();
			return true;
		}

		void World::restart(){
			entities_.clear();
			pending_.clear();
			usedBlocks_.clear();

			player_ = nullptr;
			timeLeft_ = kTimeLimit;
			state_ = GameState::Playing;
			stateTimer_ = 0.0F;
			shakeAmount_ = 0.0F;

			goalReached_ = false;
			flagSlide_ = 0.0F;
			pendingAdvance_ = false;

			//----------flagpole geometry-------------
			goalTileX_ = level_.goalTileX;
			goalHeight_ = level_.goalHeight;
			goalBaseY_ = 0.0F;
			if(goalHeight_ > 0 and goalTileX_ >= 0 and goalTileX_ < level_.map.columns()){
				///Stand the pole on the ground surface of its column.
				int groundBottom = -1;
				for(int y = level_.map.rows() - 1; y >= 0; --y){
					if(level_.map.isSolid(goalTileX_, y)){
						groundBottom = y;
						break;
					}
				}
				if(groundBottom >= 0){
					int top = groundBottom;
					while(top - 1>= 0 and level_.map.isSolid(goalTileX_, top - 1)){
						--top;
					}
					goalBaseY_ = static_cast<float>(top * TileMap::kTileSize);
				}
			}
			//-----------Player---------------------------------
			auto player = std::make_unique<Player>();

			Vec2 spawn = level_.spawnPixl;
			if(spawnTileX_ >= 0 and spawnTileX_ < level_.map.columns()){
				//Scan up from the bottom of the column to find the top of the ground
				//mass. Scanning down from row 0 would find a floating block instead.
				int groundBottom = -1;
				for(int y = level_.map.rows() - 1; y >= 0; --y){
					if(level_.map.isSolid(spawnTileX_, y)){
						groundBottom = y;
						break;
					}
				}
				if(groundBottom > 0){
					int top = groundBottom;
					while(top -1 >= 0 and level_.map.isSolid(spawnTileX_, top - 1)){
						--top;
					}
					spawn = Vec2(static_cast<float>(spawnTileX_ * TileMap::kTileSize),
						static_cast<float>((top - 2) * TileMap::kTileSize));
				}
			}

			//The spawn point is the ground surface minus two tiles; drop Mario so his
			// feet rest exactly on the surface instead of falling a little on load.
			player->position = Vec2(spawn.x, spawn.y + TileMap::kTileSize * 2.0F - player->size.y);
			player_ = player.get();
			entities_.push_back(std::move(player));

			populateEnemies();
			const Vec2 focus(player_->position.x + player_->size.x * 0.5f,
				player_->position.y + player_->size.y * 0.5F);
			camera_.snapTo(Vec2(focus.x - kViewWidth * 0.5F,
				focus.y - kViewHeight * 0.5F));
		}
		void World::add(std::unique_ptr<Entity> entity){
			if(entity){
				pending_.push_back(std::move(entity));
			}
		}
		void World::applyPending(){
			for(auto& entity : pending_){
				entities_.push_back(std::move(entity));
			}
			pending_.clear();
		}

		//---------------------------------------------
		//enemy placement
		//---------------------------------------------
		void World::populateEnemies(){
			const TileMap& map = level_.map;
			const int cols = map.columns();
			const int rows = map.rows();

			//An explicit spawn file, if present, always wins over auto-placement
			const std::string spawnPath = level_.sourcePath + ".spawn";
			std::ifstream spawnFile(spawnPath);
			if(spawnFile){
				std::string kind;
				int tx = 0;
				int ty = 0;
				int count = 0;
				while(spawnFile >> kind >> tx >> ty){
					const Vec2 origin(static_cast<float>(tx * TileMap::kTileSize),
						static_cast<float>(ty * TileMap::kTileSize));
					if(kind == "goomba"){
						auto g = std::make_unique<Goomba>();
						g->position = origin;
						add(std::move(g));
						++count;
					}else if(kind  == "koopa"){
						auto k = std::make_unique<Koopa>();
						k->position = origin;
						add(std::move(k));
						++count;
					}
				}
				applyPending();
				if(count > 0){
					return;
				}
			}
			//Auto-placement; walk the level and drop an enemy on any stretch of flat
			//ground with headroom, spaced out so they are not shoulder to shoulder.
			int cooldown = 22;  // give the player a quiet run-up at the start
			int index = 0;

			for(int x=24; x < cols - 14; ++x){
				if(cooldown > 0){
					--cooldown;
					continue;
				}
				//find the ground surface in this column.
				int groundBottom = -1;
				for(int y = rows - 1; y >= 0; --y){
					if(map.isSolid(x, y)){
						groundBottom = y;
						break;
					}
				}
				if(groundBottom < 3){
					continue;
				}
				int groundTop = groundBottom;
				while(groundTop - 1 >= 0 and map.isSolid(x, groundTop - 1)){
					--groundTop;
				}
				//Require the next two columns to share the same surface, so we never
				//place on enemy half on a ledge.
				bool flat = true;
				for(int dx = 1; dx <= 2; ++dx){
					int otherBottom = -1;
					for(int y = rows - 1; y >= 0; --y){
						if(map.isSolid(x + dx, y)){
							otherBottom = y;
							break;
						}
					}
					if(otherBottom != groundBottom){
						flat =false;
						break;
					}
				}
				if(!flat){
					continue;
				}

				const Vec2 origin(static_cast<float>(x * TileMap::kTileSize),
			static_cast<float>(groundTop * TileMap::kTileSize) - 16.0F);
				//Need three clear adn vary the gap so the rhythm is not mechanical.
				if(index % 3 == 2){
					auto koopa = std::make_unique<Koopa>();
					koopa->position = Vec2(origin.x, origin.y - 8.0F);
					add(std::move(koopa));
				}else{
					auto goomba = std::make_unique<Goomba>();
					goomba->position = origin;
					add(std::move(goomba));
				}
				++index;
				cooldown = 20 + ((x * 7) % 13);
			}
			applyPending();
		}
		//---------------------------------------------
		// sound
		//--------------------------------------------
		void World::playSfx(Sfx sfx) const {
			//Audi is optional: audio_ stays null when the machine has no sound
			//devic, and every call site can stay unconditional
			if(audio_ != nullptr){
				audio_->play(sfx);
			}
		}
		//----------------------------------------------------
		// Update
		//----------------------------------------------------
		void World::update(float dt, const Input& input){
			if(dt > kMaxFrameTime){
				dt = kMaxFrameTime;
			}
			if(input.pressed(Action::DebugToggle)){
				toggleDebug();
			}
			switch(state_){
				case GameState::Playing:
					updatePlayer(dt, input);
					for(auto& entity:entities_){
						if(entity->alive){
							entity->update(dt, *this);
						}
					}
					applyPending();
					resolvePlayerEntityCollisions();
					collectCoinTiles();
					checkGoalTouch();
					cullDeadEntities();

					//Falling out of the world is fatal.
					if(player_ != nullptr and player_->alive and !player_->dead()
						and player_->position.y > level_.map.heightPx() + 48.0f){
							killPlayer();
						}
					if(player_ != nullptr and !player_->dead()){
						timeLeft_ -= dt;
						if(timeLeft_ <= 0.0F){
							timeLeft_ = 0.0F;
							killPlayer();
						}
					}
					break;
				case GameState::Dying:
					stateTimer_ -= dt;
					if(player_ != nullptr){
						player_->update(dt, *this);
					}
					if(stateTimer_ <= 0.0F){
						if(lives_ > 0){
							restart();
						}else{
							state_ = GameState::GameOver;
							playSfx(Sfx::GameOver);
						}
					}
					break;
				case GameState::LevelComplete:
					updateLevelComplete(dt);
					break;
				case GameState::GameOver:
					break;
			}
			updateCamera(dt);
			shakeAmount_ = std::max(0.0F, shakeAmount_ - dt * 24.0F);
		}

		void World::updatePlayer(float dt, const Input& input){
			if(player_ == nullptr){
				return;
			}
			player_->setInput(input.moveAxis(), input.held(Action::Run),
				input.held(Action::Jump), input.pressed(Action::Jump),
				input.pressed(Action::Fire));
			player_->update(dt, *this);
		}
		void World::resolvePlayerEntityCollisions() {
		    if (player_ == nullptr || !player_->alive || player_->dead()) {
		        return;
		    }

		    const Rect playerBox = player_->hitbox();

		    for (auto& entity : entities_) {
		        if (!entity->alive || entity.get() == player_) {
		            continue;
		        }
		        if (!playerBox.overlaps(entity->hitbox())) {
		            continue;
		        }

		        switch (entity->kind()) {
		            case EntityKind::ScorePopup:
		            case EntityKind::Debris:
		            case EntityKind::Fireball:
		                continue;  // never interactive
		            case EntityKind::Coin:
		                collectCoin();
		                addScore(200, entity->position);
		                entity->alive = false;
		                continue;
		            case EntityKind::Mushroom:
		            case EntityKind::FireFlower:
		            case EntityKind::Star:
		                entity->onPlayerTouch(*this);
		                continue;
		            default:
		                break;
		        }

		        // Star power turns the player into a wrecking ball.
		        if (player_->starPowered() && entity->killable()) {
		            entity->onKilled(*this);
		            continue;
		        }

		        // A resting shell gets kicked; a sliding one is dangerous.
		        if (entity->kind() == EntityKind::Shell) {
		            auto* shell = static_cast<Shell*>(entity.get());
		            if (!shell->moving()) {
		                const float direction =
		                    (shell->hitbox().center().x > playerBox.center().x) ? 1.0f : -1.0f;
		                shell->kick(direction);
		                addScore(400, shell->position);
		                playSfx(Sfx::Kick);
		            } else {
		                damagePlayer();
		            }
		            continue;
		        }

		        if (!entity->killable()) {
		            continue;
		        }

		        // Stomp test: the player must be moving downward and their feet must
		        // still be above the enemy's waistline.
		        const bool falling = player_->velocity.y > 0.0f;
		        const bool above = playerBox.bottom() < entity->hitbox().center().y + 6.0f;

		        if (entity->stompable() && falling && above) {
		            if (entity->onStomped(*this)) {
		                player_->bounce(235.0f);
		                playSfx(Sfx::Stomp);
		            }
		        } else {
		            damagePlayer();
		        }
		    }
		}

		void World::collectCoinTiles(){
			if(player_ == nullptr or !player_->alive or player_->dead()){
				return;
			}

			const Rect box = player_->hitbox();
			const int x0 = static_cast<int>(std::floor(box.left() / TileMap::kTileSize));
			const int x1 = static_cast<int>(std::floor((box.right() - 1.0F) / TileMap::kTileSize));
			const int y0 = static_cast<int>(std::floor(box.top() / TileMap::kTileSize));
			const int y1 = static_cast<int>(std::floor((box.bottom() - 1.0F) / TileMap::kTileSize));

			for(int y = y0; y <= y1; ++y){
				for(int x = x0; x <= x1; ++x){
					const int tile = level_.map.at(x, y);
					if(tile >= 0 and level_.isCoinTile(tile)){
						level_.map.set(x, y, -1);
						collectCoin();
						addScore(200, Vec2(static_cast<float>(x * TileMap::kTileSize),
							static_cast<float>(y * TileMap::kTileSize)));
					}
				}
			}
		}
		void World::cullDeadEntities(){
			entities_.erase(
				std::remove_if(entities_.begin(), entities_.end(),
					[this](const std::unique_ptr<Entity>& entity){
						if(!entity->alive){
							return entity.get() != player_;
						}
						if(entity->despawnWhenFallen and
							entity->position.y > level_.map.heightPx() + 128.0F){
								return true;
							}
						//Drop things that have scrolled for off screen.
						const float camX = camera_.position().x;
						if(entity->kind() !=  EntityKind::Player and
							entity->position.x < camX - 320.0F){
								return true;
							}
						return false;
					}),
				entities_.end());
		}

		void World::updateCamera(float dt){
			if(player_ == nullptr){
				return;
			}
			const Vec2 focus(player_->position.x + player_->size.x * 0.5F,
				player_->position.y + player_->size.y * 0.5F);
			camera_.follow(focus, player_->cameraLookAhead(), dt);
		}
		//--------------------------------------------------
		// GamePlay events
		//--------------------------------------------------
		void World::addScore(int amount, const Vec2& worldPos){
			score_ += amount;
			if(amount >= 100 and worldPos.x >= 0.0F){
				add(std::make_unique<ScorePopup>(
					Vec2(worldPos.x, worldPos.y - 4.0F), amount));
			}
		}
		void World::collectCoin(){
			//Every coin route -- floor coins, block coins, "?" block 00 lands here,
			// so this is the one place the sound needs to be.
			playSfx(Sfx::Coin);
			++coins_;
			if(coins_ >= 100){
				coins_ -= 100;
				++lives_;
			}
		}
		void World::bumpBlockFromBelow(int tileX, int tileY){
			const int tile = level_.map.at(tileX, tileY);
			if(tile < 0){
				return;
			}
			const Vec2 tileOrigin(static_cast<float>(tileX * TileMap::kTileSize),
				static_cast<float>(tileY * TileMap::TileMap::kTileSize));

			if(level_.isQuestionTile(tile)){
				if(isBlockUsed(tileX, tileY)){
					playSfx(Sfx::Bump); // already emptied out
					return;
				}
				usedBlocks_.insert(tileKey(tileX, tileY));
				const Vec2 spawn(tileOrigin.x, tileOrigin.y - TileMap::kTileSize);

				//A "?" block hands out a power->up when Mario needs one and a coin when
				// he does not, which is the rule the original uses. Without this branch
				// nothing in any level could ever make Mario grow -- the mushroom,
				// flower and star existed but no code spawned them.
				const PowerState power = (player_ != nullptr) ? player_->power() : PowerState::Small;

				if(power == PowerState::Small){
					auto mushroom = std::make_unique<Mushroom>();
					mushroom->position = spawn;
					add(std::move(mushroom));
					playSfx(Sfx::PowerUpAppear);
					shake(1.5F);
					return;
				}
				if(power == PowerState::Big){
					auto flower = std::make_unique<FireFlower>();
					flower->position = spawn;
					add(std::move(flower));
					playSfx(Sfx::PowerUpAppear);
					shake(1.5F);
					return;
				}
				//Fire Mario gets the coin.
				add(std::make_unique<BlockCoin>(spawn));
				collectCoin();
				addScore(200, tileOrigin);
				shake(1.5F);
				return;
			}
			if(level_.isBrickTile(tile)){
				if(player_ != nullptr and player_->power() != PowerState::Small){
					level_.map.set(tileX, tileY, -1);
					spawnBrickDebris(*this, Vec2(tileOrigin.x + 8.0F, tileOrigin.y + 8.0F));
					addScore(50, tileOrigin);
					playSfx(Sfx::Break);
					shake(2.5F);
				}else{
					playSfx(Sfx::Bump); // small Mario can only rattle it
					shake(1.0F);
				}
				return;
			}
			playSfx(Sfx::Bump); // plain solid block
			shake(0.8F);
		}
		void World::damagePlayer(){
			if(player_ == nullptr or state_ != GameState::Playing){
				return;
			}
			player_->takeDamage(*this);
		}
		void World::killPlayer(){
			if(player_ == nullptr){
				return;
			}
			if(state_ == GameState::Playing){
				state_ = GameState::Dying;
				stateTimer_ = kDeathPause;
				if(lives_ > 0){
					--lives_;
				}
			}
			if(!player_->dead()){
				player_->kill(*this);
			}
		}
		void World::shake(float amount){
			shakeAmount_ = std::max(shakeAmount_, amount);
		}

		//-------------------------------------------------
		//flagpole goal
		//------------------------------------------------
		void World::checkGoalTouch(){
			if(goalReached_ or goalHeight_ <= 0 or player_ == nullptr
				or player_->dead() or goalBaseY_ <= 0.0F){
					return;
			}

			//The pole shaft occupies the middle of its tile column. The trigger is a
			// little wider than the shaft so brushing the pole registers even when the
			// player is moving fast.
			const float poleX = static_cast<float>(goalTileX_ * TileMap::kTileSize);
			const float poleLeft = poleX + 1.0F;
			const float poleRight = poleX + 15.0F;
			const float poleTop = goalBaseY_ - static_cast<float>(goalHeight_ * TileMap::kTileSize);

			const Rect box = player_->hitbox();
			const bool overlapsX = box.right() > poleLeft and box.left() < poleRight;
			const bool overlapsY = box.bottom() > poleTop and box.top() < goalBaseY_;

			if(!overlapsX or !overlapsY){
				return;
			}
			//Reward height, like the original: grabbing near the top is worth more.
			const float span = static_cast<float>(goalHeight_ * TileMap::kTileSize);
			const float grabbed = clampf((goalBaseY_ - box.bottom()) / span, 0.0F, 1.0F);
			addScore(1000 + static_cast<int>(4000.0F * grabbed), Vec2(-1.0F, -1.0F));

			playSfx(Sfx::Flagpole);
			beginLevelComplete();
		}
		void World::beginLevelComplete(){
			goalReached_ = true;
			state_ = GameState::LevelComplete;
			//long enough for the flag to slive down and the time bonus to tick away
			stateTimer_ = 3.4F;
			flagSlide_ = 0.0F;
			shake(2.0f);
			playSfx(Sfx::CourseClear);

			if(player_ != nullptr){
				//Stop Mario dead on the pole, facing it, so he does not run off
				player_->velocity = Vec2(0.0F, 0.0F);
			}
		}
		void World::updateLevelComplete(float dt){
			stateTimer_ -= dt;

			//Flag slides down over the first 1.2 seconds
			flagSlide_ = clampf(flagSlide_ + dt / 1.2F, 0.0F, 1.0F);

			//Drain the remaining clock into the score, 3 units per frame
			if(timeLeft_ > 0.0F){
				const float drained = std::min(timeLeft_, dt * 180.0F);
				timeLeft_ -= drained;
				score_ += static_cast<int>(drained) * 50;
			}
			if(player_ != nullptr){
				//Keep Mario pinned to the pole: gravity still applies so he settles,
				//but he never drifts sideways during the celebration never
				player_->setInput(0.0F, false, false, false, false);
				player_->velocity.x  = 0.0F;
				player_->update(dt, *this);
			}
			if(stateTimer_ <= 0.0F){
				pendingAdvance_ = true;
			}
		}

		void World::drawGoal(SDL_Renderer* renderer) const {
			if(goalHeight_ <= 0 or goalBaseY_ <= 0.0F){
				return;
			}
			const Vec2 cam = camera_.roundedPosition();
			const float poleX = static_cast<float>(goalTileX_ * TileMap::kTileSize) - cam.x;
			const float baseY = goalBaseY_ - cam.y;

			//Draw from the bottom up: shaft segments, then the ball on top
			for(int i{}; i < goalHeight_; ++i){
				const float y = baseY - static_cast<float>((i + 1) * TileMap::kTileSize);
				const char* sprite =
					(i == goalHeight_ - 1) ? "flagpole_top" : "flagpole_segment";
				atlas_.draw(renderer, sprite, poleX, y);
			}
			//The flag slides from the top of the pole down to just above the ground
			const float topY = baseY - static_cast<float>(goalHeight_ * TileMap::kTileSize);
			const float bottomY = baseY - TileMap::kTileSize * 1.5F;
			const float flagY = topY + (bottomY - topY) * flagSlide_;
			atlas_.draw(renderer, "flag", poleX - 14.0F, flagY);
		}
		//---------------------------------------------------
		// Draw
		//---------------------------------------------------
		void World::drawBackground(SDL_Renderer* renderer) const {
			SDL_SetRenderDrawColor(renderer, level_.background.r, level_.background.g,
				level_.background.b, 255);
			SDL_RenderClear(renderer);
		}
		void World::drawTiles(SDL_Renderer* renderer)const{
			Vec2 cam = camera_.roundedPosition();

			//Screen shake: offset the camera, not the world, so nothing else moves.
			if(shakeAmount_ > 0.01F){
				const float t = shakeAmount_;
				cam.x += std::sin(t * 37.0F) * t;
				cam.y += std::cos(t * 53.0F) * t;
			}
			const TileMap& map = level_.map;

			//Only iterate over the cells that can possibly be visible.
			const int x0 = std::max(0, static_cast<int>(cam.x) / TileMap::kTileSize - 1);
			const int y0 = std::max(0, static_cast<int>(cam.y) / TileMap::kTileSize - 1);
			const int x1 = std::min(map.columns() - 1,
				static_cast<int>(cam.x + kViewWidth) / TileMap::kTileSize);
			const int y1 = std::min(map.rows() - 1, static_cast<int>(cam.y + kViewHeight) / TileMap::kTileSize + 1);

			for(int y= y0; y <= y1; ++y){
				for(int x = x0; x <= x1; ++x){
					const int tile = map.at(x, y);
					if(tile < 0){
						continue;
					}
					const float sx = static_cast<float>(x * TileMap::kTileSize) - cam.x;
					const float sy = static_cast<float>(y * TileMap::kTileSize) - cam.y;

					//A used "?" block is drawn as the same tile, darkend. That saves
					//needing a separate used-block graphic in the atlas.
					if(isBlockUsed(x, y) && level_.isQuestionTile(tile)){
						tileset_.drawTinted(renderer, tile, sx, sy, 120, 90, 70);
					}else{
						tileset_.draw(renderer, tile, sx, sy);
					}
				}
			}
		}
		void World::drawEntityDebug(SDL_Renderer* renderer) const {
			SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
			const Vec2 cam = camera_.roundedPosition();

			for(const auto& entitiy : entities_){
				if(!entitiy->alive){
					continue;
				}
				const Rect box = entitiy->hitbox();
				SDL_Rect rect{};
				rect.x = static_cast<int>(box.left() - cam.x);
				rect.y = static_cast<int>(box.top() - cam.y);
				rect.w = static_cast<int>(box.size.x);
				rect.h = static_cast<int>(box.size.y);

				const bool isPlayer = (entitiy->kind() == EntityKind::Player);
				SDL_SetRenderDrawColor(renderer, isPlayer ? 0 : 255, isPlayer ? 255: 0, 255, 200);
				SDL_RenderDrawRect(renderer, &rect);
			}
		}

		void World::draw(SDL_Renderer* renderer){
			drawBackground(renderer);
			drawTiles(renderer);
			//The pole is scenery, so it goes behind the actors
			drawGoal(renderer);

			//Lower drawOrder first, so the player (50) sits in foront of enemies (20)
			//  but behind score popus (90)
			std::vector<const Entity*> order;
			order.reserve(entities_.size());
			for(const auto& entity : entities_){
				if(entity->alive){
					order.push_back(entity.get());
				}
			}
			std::stable_sort(order.begin(), order.end(),
			[](const Entity* a, const Entity* b){
				return a->drawOrder < b->drawOrder;
			});
			for(const Entity* entity : order){
				entity->draw(renderer, camera_, atlas_);
			}
			if(debug_){
				drawEntityDebug(renderer);
			}
		}
} // namespace mario
