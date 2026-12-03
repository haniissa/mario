#include <SDL2/SDL.h>
#include <vulkan/vulkan.h>

#include <SDL2/SDL_render.h>
#include <SDL2/SDL_video.h>
#include <cstdint>
#include <string>
#include <vector>
#include <vulkan/vulkan_core.h>

namespace mario{
	class VulkanPresenter{
		public:
			VulkanPresenter() = default;
			~VulkanPresenter();

			VulkanPresenter(const VulkanPresenter&) = default;
			VulkanPresenter& operator=(const VulkanPresenter&) = default;

			///Bring up the whole Vulkan stack. Returns false with a readable reason
			/// on any failure; the caller is expecte to fall back to SDL and carry on
			bool init(SDL_Window* window, int frameWidth, int frameHeight,
				std::string& error);

			///Upload "frame" (the SDL texture the game just drew into) and present it
			bool present(SDL_Renderer* renderer, SDL_Texture* frame, std::string& error);

			void shutdown();

			bool available() const {return device_ != VK_NULL_HANDLE;}

			///e.g "NVIDIA GForec RTX  3060 (NVIDIA, 1.4.303"
			const std::string& deviceName() const {return deviceName_;}

		private:
			///(Re) create the swapchain and everything ithat depends on its size
			bool createSwapchain(std::string& error);
			void destroySwapchain();

			///Letterbox the 400x224 frame intot the swapchain, keeping whole pixels
			void viewportForExtent(VkExtent2D extent, VkViewport& viewport,
				VkRect2D& scissor) const;

			///--------------vk-bootstrap object---------------
			VkInstance instance_ = VK_NULL_HANDLE;
			VkDebugUtilsMessengerEXT debugMessagner_ = VK_NULL_HANDLE;
			VkSurfaceKHR surface_ = VK_NULL_HANDLE;
			VkPhysicalDevice physical_ = VK_NULL_HANDLE;
			VkDevice device_ = VK_NULL_HANDLE;
			VkQueue graphicsQueue_ = VK_NULL_HANDLE;
			VkQueue presentQueue_ = VK_NULL_HANDLE;
			uint32_t graphicsFamily_ = 0;
			uint32_t presentFamily_ = 0;
			std::string deviceName_;

			//----------------swapchain -------------
			VkSwapchainKHR swapchain_ = VK_NULL_HANDLE;
			VkFormat swapchainFormat_ = VK_FORMAT_UNDEFINED;
			VkExtent2D swapchainExtent_{0, 0};
			std::vector<VkImage> swapchainImages_;
			std::vector<VkImageView> swapchainViews_;
			std::vector<VkFramebuffer> framebuffers_;

			//-----------------fixed pipeline------------
			VkRenderPass rendererPass_ = VK_NULL_HANDLE;
			VkPipelineLayout pipelineLayout_ = VK_NULL_HANDLE;
			VkPipeline pipeline_ = VK_NULL_HANDLE;
			VkDescriptorSetLayout descriptorLayout_ = VK_NULL_HANDLE;
			VkDescriptorPool descriptorPool_ = VK_NULL_HANDLE;
			VkDescriptorSet descriptorSet_ = VK_NULL_HANDLE;

			//-----------------the game frame, as a texture------
			int frameWidth_{};
			int frameHeight_{};
			VkImage frameImage_ = VK_NULL_HANDLE;
			VkDeviceMemory frameMemory_ = VK_NULL_HANDLE;
			VkImageView frameView_ = VK_NULL_HANDLE;
			VkSampler sampler_ = VK_NULL_HANDLE;
			VkBuffer staging_ = VK_NULL_HANDLE;
			VkDeviceMemory stagingMemory_ = VK_NULL_HANDLE;
			void* stagingMapped_ = nullptr;

			//-------------------per-frame plumbing-----------
			VkCommandPool commandPool_ = VK_NULL_HANDLE;
			VkCommandBuffer commandBuffer_ = VK_NULL_HANDLE;
			VkSemaphore imageAvailable_  = VK_NULL_HANDLE;
			VkSemaphore rendereFininshed_  = VK_NULL_HANDLE;
			VkFence inFlight_  = VK_NULL_HANDLE;

			std::vector<uint8_t> pixels_;  // CPU copy o fthe game frame
			bool validation_ = false;
	};
} // namespace mario
