#pragma once
//--------------------------------------------------------
// @file Entity.h -- the base class for everything that move in the world
//
// Entities ar eowned by World in a flat vector of unique_ptr, Update order is
// list order; draw order is controlled by `drawOrder` os the player can be
// drawin in fron of enemies without the list needing to be sorted every frame.
//
// `Enemy` is the shared middle layer fo rGoomba/Koopa/shell: is implements the
// boring 90% (gravity, tile collisison, walking, turning at walls and ledges) so
// each concrete enemy only describes what makes it different
// ----------------------------------------------------------

#include <SDL2/SDL.h>
#include <SDL2/SDL_render.h>
#include <string>

#include "../core/Camera.h"
#include "../core/Math.h"
#include "../gfx/Animation.h"
#include "../gfx/SpriteAtlas.h"
#include "../world/Collision.h"


namespace mario{
	class World;
	enum class EntityKind{
		Player,
		Goomba,
		Koopa,
		Shell,
		Coin,
		Mushroom,
		FireFlower,
		Star,
		Fireball,
		Debris,
		ScorePopup
	};

	class Entity{
		public:
			virtual ~Entity() = default;

			virtual void update(float dt, World& world) = 0;
			virtual void draw(SDL_Renderer* renderer, const Camera& camera,
				const SpriteAtlas& atlas) const = 0;
			virtual EntityKind kind() const = 0;

			///True if the player can defeat this by landing on it.
			virtual bool stompable() const {return false;}

			///Called when the player lands on top. Return  true if the stomp connected
			/// (so the player bounce)
			virtual bool onStomped(World& /*world */) {return false;}

			///Called when the player's hitbox overlaps this one, for anything the
			///player can pick up . World decides the ordering; the entity decides what
			///being touched means.
			virtual void onPlayerTouch(World& /*world*/) {}

			///Enemies get flipped upside down and killed when hit by a shell or
			///fireball; pickups get collected.
			virtual bool killable() const {return false;}
			virtual void onKilled (World& /*world*/){}


			Rect hitbox()const {return Rect(position.x, position.y, size.x, size.y);}

			bool overlaps(const Entity& other) const {
				return hitbox().overlaps(other.hitbox());
			}

			///Distance from the top of this entity to the top of `other` used to
			///decide whether a touch counts as a stomp
			float penetrationFromAbove(const Entity& other) const {
				return other.hitbox().bottom() - hitbox().top();
			}

			Vec2 position{0.0F, 0.0F};
			Vec2 velocity{0.0f, 0.0F};
			Vec2 size{16.0F, 16.0F};

			bool alive = true;
			bool facingLeft = false;
			int drawOrder = 10;

			///Entities are despawned once they fall well bellow the level
			bool despawnWhenFallen = true;
	};

	//--------------------------------------------------
	// Enemy ---gravity + tile collision + patrol behaviour.
	//--------------------------------------------------
	class Enemy : public Entity{
		public:
			void update(float dt, World& world) override;
			bool killable() const override{return true;}
			void onKilled(World& world) override;

			///Set by onKilled; the enemy flips over and falls off the screen.
			bool daying() const {return dying_;}

		protected:
			///suclass implement this to pick their sprite.
			virtual void updateAnimation(float dt) = 0;

			///Walk speed in pixels/second
			virtual float walkSpeed() const = 0;

			///How the enemy behaves when its feet meet a wall or a ledge.
			enum class TurnPolicy{
				ReverseAtWall, // turn around, never walk off a ledge (Goomba)
				ReverseAtWallAndLedge // turn around at ledges too (koopa)
			};
			virtual TurnPolicy turnPolicy() const  {return TurnPolicy::ReverseAtWall;}

			///Physics tuning, overridable per enemy.
			virtual float gravity() const {return 900.0f;}
			virtual float maxFallSpeed() const {return 400.0F;}

			void faceDirection(float direction);


			bool onGround = false;
			bool dying_ = false;
			float deathtimer_ = 0.0F; // brief pause before the enemy starts moving
			bool awake_ = false;


			///Enemies only start moving once they scroll into view.
			static constexpr float kActivationMargin = 32.0F;

			void drawSprite(SDL_Renderer* renderer, const Camera& camera, const SpriteAtlas& atlas) const;
			void drawDying(SDL_Renderer* renderer, const Camera& camera, const SpriteAtlas& atlas) const;

			Animation animation_ ;
			std::string currentFrame_;
	};
}//namespace mario
