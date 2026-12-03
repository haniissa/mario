#include "../entity/Player.h"

#include <SDL2/SDL_render.h>
#include <SDL2/SDL_stdinc.h>
#include <algorithm>
#include <cmath>
#include <memory>

#include "../core/Sfx.h"
#include "../entity/Pickups.h"
#include "../game/World.h"
#include "Entity.h"

namespace mario{
	namespace {
		//=====================physics tuning===================
		//Units are pixels and seconds. At 60fps these a walk speed of roughly
		//1.6 px/frame and a run of 2.6 px/frame, which is about where SMB3 sits
		constexpr float kGravity = 1500.0F;
		constexpr float kGravityHoldingJump = 750.0F; // floatier while rising
		constexpr float kJumpVelocity = -340.0F;  // clamp on early release
		constexpr float kMinJumpVelocity = -260.0F;
		constexpr float kMaxFallSpeed = 400.0F;

		constexpr float kWalkMax = 95.0F;
		constexpr float kRunMax = 155.0F;
		constexpr float kWalkAccel = 500.0F;
		constexpr float kRunAccel = 620.0F;
		constexpr float kAirAccel = 380.0F;
		constexpr float kFriction = 750.0F;
		constexpr float kAirFriction = 120.0F;
		constexpr float kSkidDecel = 1600.0F;

		constexpr float kCoyoteTime = 0.08F;
		constexpr float kJumpBufferTime = 0.10F;
		constexpr float kInvulnDuration = 1.8F;
		constexpr float kStarDuration = 10.0F;
		constexpr float kTransformDuration = 0.45F;
		constexpr float kFireCooldown = 0.30F;

		///------------hitboxex-----------------------
		/// The sprite is 16px wide but the body is 12, leaving 2px of slack each side.
		/// Without that, Mario snags on corners he visually cleared.
		constexpr float kBodyWidth = 12.0F;
	 	constexpr float kSmallHeight = 15.0F;
		constexpr float kBigHeight = 24.0F;

		constexpr float kMaxFireballs = 2;
	}; // namespace

	Player::Player(){
		size = Vec2(kBodyWidth, kSmallHeight);
		drawOrder = 50;
		despawnWhenFallen = false;
	}

	void Player::setInput(float axis, bool runHeld, bool jumpHeld, bool jumpPressed,
		bool firePressed){
			inputAxis_ = clampf(axis, -1.0F, 1.0F);
			runHeld_ = runHeld;
			jumpHeld_ = jumpHeld;
			jumpPressed_ = jumpPressed;
			firePressed_ = firePressed;
		}

		void Player::updateSizeforPower(){
			const float newHeight = (power_ == PowerState::Small) ? kSmallHeight : 	kBigHeight;
			const float delta = newHeight - size.y;
			size.y = newHeight;
			//Growing must extend upward, not downward, or Mario sinks into the floor
			position.y -= delta;
		}

		void Player::powerUp(PowerState target, World& world){
			if(target == PowerState::Small){
				return;
			}
			if(power_ == PowerState::Fire){
				return; // already the strongest state
			}
			if(power_ == target){
				return;
			}
			const bool wasSmall = (power_ == PowerState::Small);
			power_ = target;

			//Growin must play the freeze-frame and resize the body. Upgrading from
			//Big to Fire keeps the same hitbox, so no resize is needed
			if(wasSmall){
				updateSizeforPower();
				transformTimer_ = kTransformDuration;
			}
			world.shake(2.0F);
			world.playSfx(Sfx::PowerUp);
		}
		void Player::takeDamage(World& world){
			if(invulnTimer_ > 0.0F or starTimer_ > 0.0f or dead_){
				return;
			}
			if(power_ == PowerState::Small){
				kill(world);
				return;
			}
			power_ = PowerState::Small;
			updateSizeforPower();
			invulnTimer_ = kInvulnDuration;
			transformTimer_ = kTransformDuration;
			world.shake(3.0F);
			world.playSfx(Sfx::PowerDown);
		}
		void Player::kill(World& world){
			if(dead_){
				return;
			}
			dead_ = true;
			deathTimer_ = 0.0F;
			velocity = Vec2(0.0F, -330.0F);
			world.playSfx(Sfx::Death);
			//Death ignores collision entirely: Mario pops up and drops off screen.
			world.killPlayer();
		}
		void Player::bounce(float speed){
			velocity.y = -speed;
			jumpAscending_ = false;
		}
		float Player::cameraLookAhead() const {
			// only look ahead when actually moving, and scale with speed so a gentle
			// walk does not shove the camera
			const float speed = std::fabs(velocity.x);
			if(speed < 10.0F){
				return 0.0F;
			}
			const float t = clampf(speed / kRunMax, 0.0F, 1.0F);
			return (facingLeft ? -1.0F : 1.0F) * 28.0F * t;
		}
		void Player::update(float dt, World& world){
			if(dead_){
				//Simple ballistic death arc, no collision.
				deathTimer_ += dt;
				velocity.y += kGravity * 0.7F * dt;
				position += velocity * dt;
				currentFrame_ = "mario_small_dead";
				return;
			}

			//-----------------------timer---------------------------
			invulnTimer_ = std::max(0.0F,  invulnTimer_ - dt);
			starTimer_ = std::max(0.0F, starTimer_ - dt);
			transformTimer_ = std::max(0.0F, transformTimer_ - dt);
			fireCooldown_ = std::max(0.0F, fireCooldown_ - dt);
			skidTimer_ = std::max(0.0F, skidTimer_ - dt);


			//While transforming, hold still. This is the little freeze-frame the
			//original plays when Mario grows or shrinks .
			if(transformTimer_ > 0.0F){
				velocity.x = 0.0F;
				velocity.y += kGravity * dt;
				const CollisionResult r =
					moveAndCollide(world.map(), position, velocity, size, dt);
				onGround_ = r.landed or isOnGround(world.map(), position, size);
				updateAnimation(dt);
				return;
			}

			const bool wasONGround = onGround_;
			onGround_ = isOnGround(world.map(), position, size);

			//--------horizontal movement -----------------------
			const float maxSpeed = runHeld_  ? kRunMax : kWalkMax;
			const float targetSpeed = inputAxis_ * maxSpeed;

			float accelRate;
			if(inputAxis_ != 0.0F){
				const bool turning = (velocity.x != 0.0F) and (sign(inputAxis_) != sign(velocity.x));
				if(turning and onGround_){
					accelRate = kSkidDecel;
					skidTimer_ = 0.12F;
				}else{
					accelRate = onGround_ ? (runHeld_ ? kRunAccel : kWalkAccel) : kAirAccel;
				}
			}else{
				accelRate = onGround_ ? kFriction : kAirFriction;
			}

			velocity.x = approach(velocity.x, targetSpeed, accelRate  * dt);
			if(std::fabs(velocity.x) < 1.0F){
				velocity.x = 0.0F;
			}

			//------------------jump-------------------------
			coyoteTimer_ = onGround_ ? kCoyoteTime : std::max(0.0F, coyoteTimer_ - dt);
			jumpBufferTimer_ = jumpPressed_ ? kJumpBufferTime : std::max(0.0F, jumpBufferTimer_ - dt);

			if(jumpBufferTimer_ > 0.0F and coyoteTimer_ > 0.0F){
				//jumping while running goes slightly higher, which rewards momentum
				velocity.y = kJumpVelocity - std::fabs(velocity.x) * 0.10F;
				jumpBufferTimer_ = 0.0F;
				coyoteTimer_ = 0.0F;
				jumpAscending_ = true;
				onGround_ = false;
				world.playSfx(Sfx::Jump);
			}

			//Releasing early cuts the jump short.
			if(!jumpHeld_ and velocity.y < kMinJumpVelocity){
				velocity.y = kMinJumpVelocity;
				jumpAscending_ = false;
			}
			if(velocity.y >= 0.0F){
				jumpAscending_ = false;
			}

			//-------------------gravity-------------------
			const bool floating = jumpAscending_  && jumpHeld_ and velocity.y < 0.0F;
			velocity.y += (floating ? kGravityHoldingJump : kGravity) * dt;
			velocity.y = std::min(velocity.y, kMaxFallSpeed);

			//-----------------fireballs--------------------
			if(firePressed_ and power_ == PowerState::Fire and fireCooldown_ <= 0.0F){
				shootFireball(world);
			}

			//---------------integrate----------------------
			const CollisionResult result = moveAndCollide(world.map(), position, velocity,size, dt);

			if(result.hitCeiling and result.tileY >= 0){
				world.bumpBlockFromBelow(result.tileX, result.tileY);
			}
			if(result.hitCeiling and !wasONGround){
				//landing squash could go here; kept minimal for now
			}

			//---------------facing-------------------------
			if(inputAxis_ != 0.0F){
				facingLeft = (inputAxis_ < 0.0F);
			}

			updateAnimation(dt);
		}

		void Player::shootFireball(World& world){
			//Cap the number in flight, exactly like the original
			int active = 0;
			for(const auto & e : world.entities()){
				if(e->kind() == EntityKind::Fireball && e->alive){
					++active;
				}
			}
			if(active >= static_cast<int>(kMaxFireballs)){
				return;
			}
			const Vec2 origin(position.x + (facingLeft ? -6.0F : size.x - 2.0F), position.y + size.y * 0.4F);
			world.add(std::make_unique<Fireball>(origin, facingLeft));
			fireCooldown_ = kFireCooldown;
		}
		std::string Player::chooseFrame() const {
			const bool small = (power_ == PowerState::Small);
			const std::string prefix = small ? "mario_small_" : "mario_big_";

			if(!onGround_){
				return prefix + "skid";
			}
			if(std::fabs(velocity.x) > 6.0F){
				//distance-base cycle: the legs move in step with actual movement,
				//so walking slowly animates slowly and running looks frantic
				const int step = static_cast<int>(walkCycle_) %  3;
				return prefix + "walk" + std::to_string(step);
			}
			return prefix + "idle";
		}

		void Player::updateAnimation(float dt){
			if(onGround_ and std::fabs(velocity.x) > 6.0F){
				walkCycle_ += dt * std::fabs(velocity.x) / 14.0F;
				if(walkCycle_ > 1000.0F){
					walkCycle_ -= 1000.0F;
				}
			}else{
				walkCycle_ = 0.0F;
			}
			currentFrame_ = chooseFrame();
		}

		void Player::draw(SDL_Renderer* renderer, const Camera& camera, const SpriteAtlas& atlas) const {
			if(currentFrame_.empty() or !atlas.has(currentFrame_)){
				return;
			}
			//Post-damage invincibility flickers. Star power takes priority and uses a
			// colour cycle instead, so the tow effects never fight each other.
			if(invulnTimer_ > 0.0F and starTimer_ <= 0.0F){
				const int phase = static_cast<int>(invulnTimer_ * 20.0F) % 2;
				if(phase == 0){
					return;
				}
			}
			const Vec2 spriteSize = atlas.frameSize(currentFrame_);
			const Vec2 screen = camera.worldToScreen(position);

			//Center the 16px-wide sprite on the 12px-wide body, and align the feet so
			// the sprite sitx exactly on top of the collision box
			const float drawX = screen.x + (size.x - spriteSize.x) * 0.5F;
			const float drawY = screen.y + (size.y - spriteSize.y);

			Tint tint;
			if(starTimer_ > 0.0F){
				//rainbow cycle, roughly 12 flashes per second.
				const float t = starTimer_ * 12.0F;
				tint.r = static_cast<Uint8>(180 + 75 * std::sin(t));
				tint.g = static_cast<Uint8>(180 + 75 * std::sin(t + 2.09F));
				tint.b = static_cast<Uint8>(180 + 75 * std::sin(t + 4.18F));
			}
			atlas.draw(renderer, currentFrame_, drawX, drawY, facingLeft, tint);

			//Fire Mario gets a warm translucent overlay os the power state reads at a
			// glance without needing a whole second set of sprites.
			if(power_ == PowerState::Fire and starTimer_ <= 0.0F){
				Tint flame;
				flame.r = 255;
				flame.g = 150;
				flame.b = 40;
				flame.a = 110;
				atlas.draw(renderer, currentFrame_, drawX, drawY, facingLeft, flame);
			}
		}
}// namespace mario
