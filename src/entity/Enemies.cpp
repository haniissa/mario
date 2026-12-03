#include "Enemies.h"
#include "core/Sfx.h"
#include <SDL2/SDL_render.h>
#include <cmath>

#include "Entity.h"
#include "game/World.h"


namespace mario{
	//-----------------------------------------------
	// Enemy -- shared bhaviour
	//-----------------------------------------------
	void Enemy::faceDirection(float direction){
		if(direction == 0.0F)return;
		facingLeft = (direction < 0.0F);
	}
	void Enemy::update(float dt, World& world){
		//-----------dying: flip over and fall off the scree, ignoring terrain----------
		if(dying_){
			deathtimer_ += dt;
			velocity.y += gravity() * dt;
			position += velocity  * dt;
			updateAnimation(dt);
			if(deathtimer_ > 1.5F or position.y > world.map().heightPx() + 96.0F){
				alive = false;
			}
			return;
		}

		///-------------activation: do not start walking until nearly on screen
		///Without this this, every enemy in the level marches off its platform long
		///before the player arrives.
		if(!awake_){
			const float triggerX = world.camera().position().x + World::kViewWidth + kActivationMargin;
			if(position.x < triggerX){
				awake_ = true;
			}else{
				//still needs gravity so it does not float if places in the air.
				velocity.y += gravity() * dt;
				velocity.y = std::min(velocity.y, maxFallSpeed());
				moveAndCollide(world.map(), position, velocity, size, dt);
				updateAnimation(dt);
				return;
			}
		}
		//----------------horizontal patrol-------------------
		const float speed = walkSpeed();
		if(speed > 0.0F){
			if(velocity.x == 0.0F){
				velocity.x = facingLeft ? -speed : speed;
			}else{
				velocity.x = facingLeft ? -std::fabs(velocity.x) : std::fabs(velocity.x);
			}
		}
		//--------------------gravity-------------------------
		velocity.y += gravity() * dt;
		velocity.y = std::min(velocity.y, maxFallSpeed());

		//------move------------------------------------------
		const CollisionResult result =
			moveAndCollide(world.map(), position, velocity, size, dt);

		const bool blocked = result.hitLeft or result.hitRight;
		if(blocked){
			facingLeft = !facingLeft;
		}else if(turnPolicy() == TurnPolicy::ReverseAtWallAndLedge and result.landed){
			///look on pixel past the leading edge. if there is on ground there,
			///turn around rather than walking off.
			const float probeX = facingLeft ? (position.x - 1.0F)
								: (position.x + size.x + 1.0F);
			const float probeY = position.y + size.y + 1.0;
			if(!world.map().isSolidAtPixel(probeX, probeY)){
				facingLeft = !facingLeft;
			}
		}
		///walke up shortly after landing if it was placed mid-air.
		updateAnimation(dt);
	}
	void Enemy::onKilled(World& world){
		if(dying_){
			return;
		}
		dying_ = true;
		deathtimer_ = 0.0F;
		velocity  = Vec2(0.0F, -220.0F);
		world.addScore(200, position);
		//knocked out by a shell, a fireball or star power --- not by a stomp,
		//which has its own sound on the player side.
		world.playSfx(Sfx::EnemyHit);
	}

	void Enemy::drawSprite(SDL_Renderer* renderer, const Camera& camera,
		const SpriteAtlas& atlas  ) const{
			if(currentFrame_.empty()) return;
			const Vec2 screen = camera.worldToScreen(position);
			atlas.draw(renderer, currentFrame_, screen.x, screen.y, facingLeft);
		}
		///-------------------------------------------
		/// Goomba
		///------------------------------------------
		Goomba::Goomba(){
			size = Vec2(16.0f, 16.0F);
			drawOrder = 20;
			currentFrame_ = "goomba_walk0";
		}
		bool Goomba::onStomped(World& world){
			if(squashed_)return false;
			squashed_ = true;
			squashTimer_ = 0.45F;
			velocity = Vec2(0.0F, 0.0F);
			world.addScore(100, position);
			return true;
		}
		void Goomba::update(float dt, World& world){
			if(squashed_){
				squashTimer_ -= dt;
				//Freeze in place, then vanish.
				if(squashTimer_ <= 0.0F){
					alive = false;
				}
				currentFrame_  = "goomba_flat";
				return;
			}
			Enemy::update(dt, world);
		}
		void Goomba::updateAnimation(float dt){
			animTime_ += dt;
			if(dying_){
				currentFrame_ = "goomba_walk0";
				return;
			}
			const int frame = static_cast<int>(animTime_ * 6.0F) % 2;
			currentFrame_ = frame == 0 ? "goomba_walk0" : "goomba_walk1";
		}
		void Goomba::draw(SDL_Renderer* renderer, const Camera& camera,
			const SpriteAtlas& atlas) const {
				drawSprite(renderer, camera, atlas);
			}

			//----------------------------------------------
			// Koopa
			//----------------------------------------------
			Koopa::Koopa(){
				size = Vec2(16.0F, 24.0F);
				drawOrder = 20;
				currentFrame_ = "koopa_walk0";
			}
			bool Koopa::onStomped(World& world){
				//a stomped Koopa leaves its shell behind at the same spot
				auto shell = std::make_unique<Shell>(Vec2(position.x, position.y + 8.0F),
					facingLeft);
				world.add(std::move(shell));
				world.addScore(100, position);
				alive = false;
				return true;
			}
			void Koopa::update(float dt, World& world) {Enemy::update(dt, world);}
			void Koopa::updateAnimation(float dt){
				animeTime_ += dt;
				if(dying_){
					currentFrame_ = "koopa_walk0";
					return;
				}
				const int frame = static_cast<int>(animeTime_ * 5.0F) % 2;
				currentFrame_ = frame == 0 ? "koopa_walk0" : "koopa_walk1";
			}
			void Koopa::draw(SDL_Renderer* renderer, const Camera& camera,
				const SpriteAtlas& atlas) const {
					drawSprite(renderer, camera, atlas);
				}
			//--------------------------------------------
			// Shell
			//-------------------------------------------
			Shell::Shell(const Vec2& origin, bool faceLeft){
				position = origin;
				size = Vec2(16.0F, 16.0F);
				drawOrder = 20;
				facingLeft = faceLeft;
				currentFrame_ = "koopa_shell";
				//Do not start patrolling; a shell only moves when kicked
				awake_ = true;
				wakeTimer_ = 0.35F;
			}
			void Shell::kick(float direction){
				moving_ = true;
				facingLeft = (direction < 0.0F);
				velocity.x = facingLeft ? -walkSpeed() : walkSpeed();
			}

			bool Shell::onStomped(World& world){
				//stomping a moving shell stops it
				if(moving_){
					moving_ = false;
					velocity.x = 0.0F;
					world.playSfx(Sfx::ShellStop);
					return true;
				}
				return true;
			}
			void Shell::onPlayerTouch(World& world){
				(void)world;
				//Only a *stationary* shell  kicked; that is handled by the player
				//side so the direction is known. Nothing to do here.
			}
			void Shell::update(float dt, World& world){
				if(wakeTimer_ > 0.0F){
					wakeTimer_ -= dt;
				}

				//Gravity + movement. Unlike other enemies the shell keeps its speed, so
				// // it cannot be steered by the walkSpeed() helper
				velocity.y += gravity() * dt;
				velocity.y = std::min(velocity.y, maxFallSpeed());

				const float speed = moving_ ? 210.0F : 0.0f;
				velocity.x = moving_ ? (facingLeft ? -speed : speed) : 0.0F;

				const CollisionResult result =
					moveAndCollide(world.map(), position, velocity, size, dt);

				if(result.hitLeft || result.hitRight){
					facingLeft = !facingLeft;
					if(moving_) world.playSfx(Sfx::Bump); /// a sliding shell clonks off a wall
				}

				//A moving shell bowls over anything over anything it runs into

				//A moving shell bowls over anything over anything it runs into
				if(moving_){
					for(const auto& other : world.entities()){
						if(other.get() == this || !other->alive) continue;
						if(other->kind() == EntityKind::Player) continue;
						if(!other->killable()) continue;
						if(hitbox().overlaps(other->hitbox()))other->onKilled(world);
					}
				}
				animTime_ += dt;
				currentFrame_ = "koopa_shell";
			}

			void Shell::draw(SDL_Renderer* renderer, const Camera& camera,
				const SpriteAtlas& atlas) const {
					drawSprite(renderer, camera, atlas);
				}
} // namespace mario
