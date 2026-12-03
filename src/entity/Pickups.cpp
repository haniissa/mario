#include "../entity/Pickups.h"
#include "../entity/Effects.h"
#include <SDL2/SDL_render.h>
#include <cmath>
#include "../core/Sfx.h"
#include "../game/World.h"
#include "core/Camera.h"
#include "gfx/SpriteAtlas.h"
namespace mario{
	namespace  {
		constexpr float kEmergeDuration = 0.5F;
		constexpr float kEmergeDistance = 16.0F;
	} // namespace mario
	//--------------------------------------------------------
	// Pickup
	//--------------------------------------------------------

	Pickup::Pickup(PowerState grants) : grants_(grants){
		size = Vec2(16.0F, 16.0F);
		drawOrder = 30;
		setEmerge(kEmergeDuration);
	}

	void Pickup::update(float dt, World& world){
		animationTime_ += dt;

		//While emerging, slide upward out of the block and ignore physics
		if (emerging()) {
	        if (!emergeStartCaptured_) {
	            emergeStartY_ = position.y;
	            emergeStartCaptured_ = true;
	        }
	        emergeDelay_ -= dt;
	        const float t = 1.0f - clampf(emergeDelay_ / emergeTotal_, 0.0f, 1.0f);
	        position.y = emergeStartY_ - kEmergeDistance * t;
	        velocity = Vec2(0.0f, 0.0f);
	        return;
	    }
		const float speed = walkSpeed();

		//Items that walk turn around when they bump into a wall, but they do NOT
		//stop at a ledge: a mushroom has to be able to walk off the block it came
		//out of, or it would pace along the top of that block forever while Mario
		//stands underneath it. Falling into a pit is a real (and original) risk
		if(speed > 0.0F){
			if(velocity.x == 0.0F){
				velocity.x = speed; // start moving to the right
			}
		 	const int aheadTile = static_cast<int>(
	            std::floor((velocity.x > 0.0f ? position.x + size.x + 1.0f : position.x - 1.0f) /
	                TileMap::kTileSize));

			const bool wallAhead = world.map().isSolid(aheadTile,
				static_cast<int>(std::floor((position.y + size.y * 0.5F) / TileMap::kTileSize)));
			if(wallAhead){
				velocity.x = -velocity.x;
			}
		}
		velocity.y += gravity() * dt;
		velocity.y = std::min(velocity.y, 320.0F);

		const CollisionResult result = moveAndCollide(world.map(), position, velocity, size, dt);

		if(result.landed){
			if(bounces()){
				velocity.y = -200.0F;
			}
			onGround_ = true;
		}else{
			onGround_ = false;
		}
		if(result.hitLeft or result.hitRight){
			velocity.x = (speed > 0.0F) ? -velocity.x : 0.0F;
		}
	}
	void Pickup::draw(SDL_Renderer* renderer, const Camera& camera,
		const SpriteAtlas& atlas) const {
			const Vec2 screen = camera.worldToScreen(position);
			atlas.draw(renderer, spriteName(), screen.x, screen.y);
	}

	//---------------------------------------------------------
	// BlockCoin -- the coin that pops out of a "?" block
	//---------------------------------------------------------
	BlockCoin::BlockCoin(const Vec2& origin) : startY_(origin.y){
		position = origin;
		size = Vec2(16.0F, 16.0F);
		velocity = Vec2(0.0F, -260.0F);
		drawOrder = 40;
		despawnWhenFallen = false;
	}

	void BlockCoin::update(float dt, World& world){
		(void)world;
		life_ += dt;

		velocity.y += 1500.0F * dt;
		position += velocity * dt;

		//Gone after a short hop, or once it falls back below where it started
		if(life_ > 0.65F or (velocity.y  > 0.0F and position.y > startY_ + 8.0F)){
			alive = false;
		}
	}

	void BlockCoin::draw(SDL_Renderer* renderer, const Camera& camera,
		const SpriteAtlas& atlas) const{
		//Spin through the four coin frames
		const int frame = static_cast<int>(life_ * 24.0f) % 4;
		const Vec2 screen  = camera.worldToScreen(position);
		atlas.draw(renderer, "coin" + std::to_string(frame), screen.x, screen.y);
	}

	//---------------------------------------------------
	// Power-ups
	//---------------------------------------------------
	void Mushroom::onCollected(World& world){
		if(world.player() != nullptr){
			world.player()->powerUp(PowerState::Big, world);
		}
		world.addScore(1000, position);
		alive = false;
	}

	void OneUp::onCollected(World& world){
		world.addLife();
		world.addScore(0, position);
		world.playSfx(Sfx::OneUp);
		alive = false;
	}

	void FireFlower::onCollected(World& world){
		if(world.player() != nullptr){
			world.player()->powerUp(PowerState::Fire, world);
		}
		world.addScore(1000, position);
		world.playSfx(Sfx::Star);
		alive = false;
	}
	void Star::onCollected(World& world){
		if(world.player() != nullptr){
			world.player()->grantStar();
		}
		world.addScore(1000, position);
		world.playSfx(Sfx::Star);
		alive = false;
	}

	//-----------------------------------------------
	// Fireball
	//-----------------------------------------------
	Fireball::Fireball(const Vec2& origin, bool facingLeft){
		position = origin;
		size = Vec2(8.0F, 8.0F);
		velocity = Vec2(facingLeft ? -240.0F : 240.0F, 60.0F);
		this->facingLeft = facingLeft;
		drawOrder =45;
	}

	void Fireball::update(float dt, World& world){
		life_ += dt;
		spin_ += dt * 12.0F;

		velocity.y += 1100.0F * dt;
		velocity.y = std::min(velocity.y, 300.0F);

		const CollisionResult result =
			moveAndCollide(world.map(), position, velocity, size, dt);

		//Bounce off the floor and the ceiling, but die against a wall
		if(result.landed){
			velocity.y = -190.0F;
		}
		if(result.hitCeiling){
			velocity.y = 60.0F;
		}
		if(result.hitLeft or result.hitRight){
			alive = false;
			world.add(std::make_unique<Poof>(position + Vec2(0.0F, size.y * 0.5F)));
			return;
		}
		//Fizzle out after a couple of seconds or once it leaves the level.
		if(life_ > 3.0F){
			alive = false;
			return;
		}
		if(position.x < world.camera().position().x - 32.0F or
			position.x > world.camera().position().x + World::kViewWidth + 32.0F){
				alive = false;
			}
	}


	void Fireball::draw(SDL_Renderer* renderer, const Camera& camera,
	const SpriteAtlas& atals) const {
		const Vec2 screen = camera.worldToScreen(position);
		//Fake rotation by flipping the sprite as the spin passes each half turn.
		const bool flip = (static_cast<int>(spin_) % 2) != 0;
		atals.draw(renderer, "fireball", screen.x, screen.y, flip);
	}
} // namespace mario
