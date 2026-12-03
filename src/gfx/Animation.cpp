#include "../gfx/Animation.h"

namespace mario{
	const std::string Animation::kMissing = "";

	void Animation::setFrames(std::vector<std::string> names, float frameDuration, bool loop){
		frames_ = std::move(names);
		frameDuration_ = frameDuration > 0.0F ? frameDuration : 0.1F;
		loop_ = loop;
		reset();
	}
	void Animation::reset(){
		elapsed_  = 0.0F;
		current_ = 0;
		finished_ = false;
	}

	void Animation::update(float dt){
		if(frames_.empty() or finished_){
			return;
		}
		elapsed_ += dt;

		//A while loop rather than a single step, so a huge dt (e.g after the
		// window was dragged) cannot leave the animation stuck behind.
		while(elapsed_ >= frameDuration_){
			elapsed_ -= frameDuration_;

			if(current_ + 1 < static_cast<int>(frames_.size())){
				++current_;
			}else if(loop_){
				current_ = 0;
			}else{
				finished_ = true;
				elapsed_ = 0.0F;
				break;
			}
		}
	}
	const std::string& Animation::currentFrame() const {
		if(frames_.empty()){
			return kMissing;
		}
		return frames_[static_cast<std::size_t>(current_)];
	}
}
