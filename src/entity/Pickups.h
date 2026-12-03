#pragma once
//----------------------------------------------------------
// @file Pickups.h -- coins, power-ups and the fireball projectile
//
// All of them share the same basic needs (gravity, tile collision, a sprite),
// so `emergeDelay_` models the little rise-out-of-the-block animation: while it is
// counting down the item is drawn sliding up out of the block and does not
// collide with anything yet
//
#include <SDL2/SDL_render.h>
#include <string>
#include "Enemies.h"
#include "Entity.h"
#include "Player.h"

namespace mario {
	///base for items that fall, walk and get collected
	class Pickup : public Entity{
		public:
			explicit Pickup(PowerState grants);
			void update(float dt, World& world) override;
			void draw(SDL_Renderer* renderer, const Camera& camera,
				const SpriteAtlas& atlas) const override;

			///Collect on contact -- but not while still rising out of the block
			void onPlayerTouch(World& world) override{
				if(!emerging()){
					onCollected(world);
				}
			}

			///White power state this item grants (Star uses Small and  overrides).
			PowerState grants() const {return grants_;}

		protected:
			///items start stationary and start moving once they finish emerging
			virtual float walkSpeed() const {return 0.0F;}
			virtual float gravity() const {return 900.0F;}
			virtual bool bounces() const {return false;}
			virtual std::string spriteName() const = 0;
			virtual void onCollected(World& world) = 0;

			void setEmerge(float duration){
				emergeDelay_ = duration;
				emergeTotal_ = duration;
			}
			bool emerging() const {return emergeDelay_ > 0.0F;}
		 	PowerState grants_;
      		float emergeDelay_ = 0.0f;
       		float emergeTotal_ = 0.0f;
        	float lifetime_ = 0.0f;
         	bool onGround_ = false;
          	float animationTime_ = 0.0F;

            ///Captured on teh first update, once the spawn position is final
            float emergeStartY_ = 0.0F;
            bool emergeStartCaptured_ = false;
	};

	/// The coin that pops out of a bumped "?" block
	class BlockCoin : public Entity {
		public:
			explicit BlockCoin(const Vec2& origin);
			void update(float dt, World& world) override;
			void draw(SDL_Renderer* renderere, const Camera& camera,
				const SpriteAtlas& atlas) const override;
			EntityKind kind() const override {return EntityKind::Coin;}
		private:
			float life_ = 0.0F;
			float startY_ = 0.0F;
	};

	///Super Mushroom: grows small Mario
	class Mushroom : public Pickup {
		public:
			Mushroom() : Pickup(PowerState::Big){}
			EntityKind kind() const override  {return EntityKind::Mushroom;}
		protected:
			float walkSpeed() const override {return 60.0F;}
			std::string spriteName() const override  {return "mushroom";}
			void onCollected(World& world) override;
	};

	///1-Up Mushroom: extra life. Shares the mushroom's behaviour
	class OneUp : public Pickup{
		public:
			OneUp() : Pickup(PowerState::Small){}
			EntityKind kind() const override {return EntityKind::Mushroom;}
		protected:
			float walkSpeed() const override {return 60.0F;}
			std::string spriteName() const override {return "one_up";}
			void onCollected(World& world) override;
	};
	///fire Flower: upgrades to Fire Mario. Sits still
	class FireFlower : public Pickup{
		public:
			FireFlower() : Pickup(PowerState::Fire){}
			EntityKind kind() const override {return EntityKind::FireFlower;}

		protected:
			std::string spriteName() const override {return "fire_flower";}
			void onCollected(World& world) override;
	};
	///Starman: temporary invincibility, and it bounces.
	class Star : public Pickup {
		public:
			Star() : Pickup(PowerState::Small){}
			EntityKind kind() const override {return EntityKind::Star;}
		protected:
			float walkSpeed() const override {return 90.0f;}
			bool bounces() const override { return true;}
			std::string spriteName() const override {return "star";}
			void onCollected(World& world) override;
	};
	///Mario's firball. Bounces along the ground and dies on a wall.
	class Fireball : public Entity{
		public:
			Fireball(const Vec2& origin, bool facingLeft);
			void update(float dt, World& world) override;
			void draw(SDL_Renderer* renderer, const Camera& camera,
				const SpriteAtlas& atals) const override;
			EntityKind kind() const override {return EntityKind::FireFlower;}

			bool stompable() const override {return false;}
		private:
			float life_ = 0.0F;
			float spin_ = 0.0F;
	};
} // namespace mario
