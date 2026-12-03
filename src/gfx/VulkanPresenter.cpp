#include "../gfx/VulkanPresenter.h"
#include <SDL2/SDL_error.h>
#include <SDL2/SDL_pixels.h>
#include <SDL2/SDL_render.h>
#include <SDL2/SDL_vulkan.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <VkBootstrap.h>
#include <fstream>
#include <ios>
#include <vector>
#include <vulkan/vulkan_core.h>

#include "../core/AssetPath.h"


namespace mario{
	namespace {
		constexpr  const char* kVertShader = "shaders/frame.vert.spv";
		constexpr  const char* kFragShader = "shaders/frame.frag.spv";

		///Pick a memory type that both the resource and the caller can live with
		/// (vk-bootstrap o1.4.350 leaves this to the application)
		uint32_t findMemoryType(const VkPhysicalDeviceMemoryProperties& properties,
			uint32_t typeBits, VkMemoryPropertyFlagBits required){
				for(uint32_t i = 0; i < properties.memoryTypeCount; ++i){
					const bool allowed = (typeBits & (1u << i)) != 0;
					const bool suitable =
						(properties.memoryTypes[i].propertyFlags & required) == required;
					if(allowed && suitable){
						return i;
					}
				}
				return 0;
			}
		///Read a SPIR-V blob. Shaders are compiled by glslangValidatior at build time
		///and dropped next to the executable, so this is just a file read.
		bool readFile(const std::string& path, std::vector<char>& out){
			std::ifstream file(resolveAsset(path), std::ios::ate | std::ios::binary);
			if(!file.is_open()){
				return false;
			}
			const std::streamsize size = file.tellg();
			out.resize(static_cast<std::size_t>(size));
			file.seekg(0);
			file.read(out.data(), size);
			return true;
		}
	} //namespace

	VulkanPresenter::~VulkanPresenter() {shutdown();}
	//-------------------------------------------
	//Setup
	//-------------------------------------------
	bool VulkanPresenter::init(SDL_Window* window, int frameWidth, int frameHeight, std::string& error){
		frameWidth_ = frameWidth;
		frameHeight_ = frameHeight;


		///-------------------instance -------------------------
		/// SDL knows which surface extensions its window needs; hand them stright
		/// to vk-bootstrap rather than guessing.
		unsigned int extensionCont = 0;
		if(!SDL_Vulkan_GetInstanceExtensions(window, &extensionCont, nullptr)){
		 		error = std::string("SDL_Vulkan_GetInstanceExtensions failed: ") +
				SDL_GetError();
				return false;
			}
		std::vector<const char*> extensions(extensionCont);
		SDL_Vulkan_GetInstanceExtensions(window, &extensionCont, extensions.data());

		vkb::InstanceBuilder builder;
		auto instanceRect = builder.set_app_name("Super Mario Bros. 3 - C++ / SDL2")
			.require_api_version(1, 1, 0)
			.enable_extensions(extensions)
			.build();
		if(!instanceRect){
			error = "vkb::InstanceBuilder failed: " +
				instanceRect.error().message();
			return false;
		}
		vkb::Instance vkbInstance = instanceRect.value();
		instance_ =  vkbInstance.instance;

		//--------------------------surface----------------------
		if(!SDL_Vulkan_CreateSurface(window, instance_, &surface_)){
			error = std::string("SDL_Vulkan_CreateSurface failed: ") + SDL_GetError();
			return false;
		}
		//----------------physical device----------------------
		auto deviceRet = vkb::PhysicalDeviceSelector(vkbInstance)
			.set_surface(surface_)
			.set_minimum_version(1, 1)
			.prefer_gpu_device_type(vkb::PreferredDeviceType::discrete)
			.select();
		if(!deviceRet){
			error = "no suitable Vulkan device: " + deviceRet.error().message();
			return false;
		}
		vkb::PhysicalDevice vkbPhysical = deviceRet.value();
		physical_ = vkbPhysical.physical_device;

		auto logicalRet = vkb::DeviceBuilder(vkbPhysical).build();
		if(!logicalRet){
			error = "vkb::DeviceBuilder failed: " + logicalRet.error().message();
			return false;
		}
		vkb::Device vkbDevice = logicalRet.value();
		device_ = vkbDevice.device;

		auto graphicsQueue = vkbDevice.get_queue_and_index(vkb::QueueType::graphics);
		auto presentQueue = vkbDevice.get_queue_and_index(vkb::QueueType::present);
		if(!graphicsQueue or !presentQueue){
			error = "device has no graphics/present queue";
			return false;
		}
		graphicsQueue_ = graphicsQueue->first;
		graphicsFamily_ = graphicsQueue->second;
		presentQueue_ = presentQueue->first;
		presentFamily_ = presentQueue->second;

		//Presenting from a different queue famil needs an ownership transfer on
		//every frame. Every desktop derive puts graphics and present in the same
		//family, so rather than write that path we refuse the rare case and let
		//the caller fall back to SDL.
		if(graphicsFamily_ != presentFamily_){
			error = "graphics and present queue are in different families";
			return false;
		}
		deviceName_ = vkbPhysical.properties.deviceName;
		deviceName_ += "(Vulkan " +
			std::to_string(VK_VERSION_MAJOR(vkbPhysical.properties.apiVersion))+
			"." +
			std::to_string(VK_VERSION_MINOR(vkbPhysical.properties.apiVersion)) +
			")";
		//------------swapchain and everything that depends on its size -------------
		if(!createSwapchain(error)){
			return false;
		}
		///---------------the game frame as a Vulkn image--------------
		//R8G8B8A8 because SDL_RenderReadPixels hands back RGBA byte order.
		{
			VkImageCreateInfo info{};
			info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
			info.imageType = VK_IMAGE_TYPE_2D;
			info.format = VK_FORMAT_R8G8B8A8_UNORM;
			info.extent = {static_cast<uint32_t>(frameWidth_),
				static_cast<uint32_t>(frameHeight_), 1};
			info.mipLevels = 1;
			info.arrayLayers = 1;
			info.samples = VK_SAMPLE_COUNT_1_BIT;
			info.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
			// GENERAL keeps the image usable as both a copy target and a sampled
			// source with no pre-frame layout transitions
			info.initialLayout = VK_IMAGE_LAYOUT_GENERAL;
			if(vkCreateImage(device_, &info, nullptr, &frameImage_) != VK_SUCCESS){
				error = "vkCreateImage (frame) failed";
				return false;
			}
			VkMemoryRequirements req{};
			vkGetImageMemoryRequirements(device_, frameImage_, &req);
			VkMemoryAllocateInfo alloc{};
			alloc.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
			alloc.allocationSize = req.size;
			alloc.memoryTypeIndex = findMemoryType(vkbPhysical.memory_properties,
					req.memoryTypeBits,
					VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
			if(vkAllocateMemory(device_, &alloc, nullptr, &frameMemory_) != VK_SUCCESS){
				error = "vkAllocateMemory (frame) failed";
				return false;
			}
			vkBindImageMemory(device_, frameImage_,  frameMemory_, 0);

			VkImageViewCreateInfo view{};
			view.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
			view.image = frameImage_;
			view.viewType = VK_IMAGE_VIEW_TYPE_2D;
			view.format = VK_FORMAT_R8G8B8A8_UNORM;
			view.viewType = VK_IMAGE_VIEW_TYPE_2D;
			view.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
			if(vkCreateImageView(device_, &view, nullptr, &frameView_) != VK_SUCCESS){
				error = "vkCreateImageView (frame) failed";
				return false;
			}
		}
		//-------------------staging buffer the CPU writes into each frame-------
		const VkDeviceSize frameBytes = static_cast<VkDeviceSize>(frameWidth_) * frameHeight_ * 4;
		{
			VkBufferCreateInfo info{};
			info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
			info.size = frameBytes;
			info.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
			info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
			if(vkCreateBuffer(device_, &info, nullptr, &staging_) != VK_SUCCESS){
				error = "vkCreateBuffer (staging) failed";
				return false;
			}
			VkMemoryRequirements req{};
			vkGetBufferMemoryRequirements(device_, staging_, &req);
			VkMemoryAllocateInfo alloc;
			alloc.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
			alloc.allocationSize = req.size;
			alloc.memoryTypeIndex =
				findMemoryType(vkbPhysical.memory_properties, req.memoryTypeBits,
					VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
			if(vkAllocateMemory(device_, &alloc, nullptr, &stagingMemory_) != VK_SUCCESS){
				error = "vkAllocateMemory (staging) failed";
				return false;
			}
			vkBindBufferMemory(device_, staging_, stagingMemory_, 0);
			if(vkMapMemory(device_, stagingMemory_, 0, frameBytes, 0, &stagingMapped_) != VK_SUCCESS){
				error = "vkMapMemory (staging) failed";
				return false;
			}
		}
		//--------------sampler: nearest neighbour, so the pixels stay square-----
		{
			VkSamplerCreateInfo info{};
			info.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
			info.magFilter = VK_FILTER_NEAREST;
			info.minFilter = VK_FILTER_NEAREST;
			info.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
			info.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
			info.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
			info.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
			if(vkCreateSampler(device_, &info, nullptr, &sampler_) != VK_SUCCESS){
				error = "vkCreateSampler failed";
				return false;
			}
		}
		//-----------------desscriptor set: once combined image sampler-----
		{
			VkDescriptorSetLayoutBinding binding{};
			binding.binding = 0;
			binding.descriptorType =  VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
			binding.descriptorCount = 1;
			binding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

			VkDescriptorSetLayoutCreateInfo info{};
			info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
			info.bindingCount = 1;
			info.pBindings = &binding;
			if(vkCreateDescriptorSetLayout(device_, &info, nullptr, &descriptorLayout_) != VK_SUCCESS){
				error = "vkCreateDescriptorSetLayout failed";
				return false;
			}
			VkDescriptorPoolSize size{};
			size.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
			size.descriptorCount = 1;
			VkDescriptorPoolCreateInfo pool{};
			pool.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
			pool.maxSets = 1;
			pool.poolSizeCount = 1;
			pool.pPoolSizes = &size;
			if(vkCreateDescriptorPool(device_, &pool, nullptr, &descriptorPool_) != VK_SUCCESS){
				error = "vkCreateDescriptorPool failed";
				return false;
			}
			VkDescriptorSetAllocateInfo alloc{};
			alloc.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
			alloc.descriptorPool = descriptorPool_;
			alloc.descriptorSetCount = 1;
			alloc.pSetLayouts = &descriptorLayout_;
			if(vkAllocateDescriptorSets(device_, &alloc, &descriptorSet_) != VK_SUCCESS){
				error = "vkAllocateDescriptorSets failed";
				return false;
			}
			VkDescriptorImageInfo imageInfo{};
			imageInfo.sampler = sampler_;
			imageInfo.imageView = frameView_;
			imageInfo.imageLayout = VK_IMAGE_LAYOUT_GENERAL;

			VkWriteDescriptorSet write{};
			write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
			write.dstSet = descriptorSet_;
			write.dstBinding = 0;
			write.descriptorCount = 1;
			write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
			write.pImageInfo = &imageInfo;
			vkUpdateDescriptorSets(device_, 1, &write, 0, nullptr);
		}
		//----graphics pipeline-----------------------
		{
			std::vector<char> vertCode;
			std::vector<char> fragCode;
			if(!readFile(kVertShader, vertCode) or !readFile(kFragShader, fragCode)){
				error = "could not read shaders/*.spv (build with the shaders target)";
			}

			VkShaderModuleCreateInfo moduleInfo{};
			moduleInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;

			VkShaderModule vertModule = VK_NULL_HANDLE;
			moduleInfo.codeSize = vertCode.size();
			moduleInfo.pCode = reinterpret_cast<const uint32_t*>(vertCode.data());
			if(vkCreateShaderModule(device_, &moduleInfo, nullptr, &vertModule) != VK_SUCCESS){
				error = "vkCreateShaderModule (vertex) failed";
				return false;
			}
			VkShaderModule fragModule = VK_NULL_HANDLE;
			moduleInfo.codeSize = fragCode.size();
			moduleInfo.pCode  = reinterpret_cast<const uint32_t*>(fragCode.data());
			if(vkCreateShaderModule(device_, &moduleInfo, nullptr, &fragModule) != VK_SUCCESS){
				vkDestroyShaderModule(device_, vertModule, nullptr);
				error = "vkCreateShaderModule (fragment) failed";
				return false;
			}
			VkPipelineShaderStageCreateInfo stages[2]{};
			stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
			stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
			stages[0].module = vertModule;
			stages[0].pName = "main";
			stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
			stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
			stages[1].module = fragModule;
			stages[1].pName  = "main";

			//No vertex buffer: the triangle is generated in the vertes shader
			VkPipelineVertexInputStateCreateInfo vertexInput{};
			vertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

			VkPipelineInputAssemblyStateCreateInfo assembly{};
			assembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
			assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;


			//Viewport and scissor are dynamic: the window can be resized at any
			//time without rebuilding the pipeline
			VkPipelineViewportStateCreateInfo viewportState{};
			viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
			viewportState.viewportCount = 1;
			viewportState.scissorCount = 1;

			VkPipelineRasterizationStateCreateInfo raster{};
			raster.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
			raster.polygonMode = VK_POLYGON_MODE_FILL;
			raster.cullMode = VK_FRONT_FACE_COUNTER_CLOCKWISE;
			raster.lineWidth = 1.0F;

			VkPipelineMultisampleStateCreateInfo multisample{};
			multisample.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
			multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

			VkPipelineColorBlendAttachmentState blendAttachment{};
			blendAttachment.colorWriteMask =
				VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
				VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
			blendAttachment.blendEnable = VK_FALSE;

			VkPipelineColorBlendStateCreateInfo blend{};
			blend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
			blend.attachmentCount = 1;
			blend.pAttachments = &blendAttachment;
			blend.pAttachments = &blendAttachment;

			VkDynamicState dynamicStates[] = {VK_DYNAMIC_STATE_VIEWPORT,
			 VK_DYNAMIC_STATE_SCISSOR};

			VkPipelineDynamicStateCreateInfo dynamic{};
			dynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
			dynamic.dynamicStateCount = 2;
			dynamic.pDynamicStates = dynamicStates;

			VkPipelineLayoutCreateInfo layoutInfo{};
			layoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
			layoutInfo.setLayoutCount = 1;
			layoutInfo.pSetLayouts = &descriptorLayout_;
			if(vkCreatePipelineLayout(device_, &layoutInfo, nullptr, &pipelineLayout_) != VK_SUCCESS){
				vkDestroyShaderModule(device_, vertModule, nullptr);
				vkDestroyShaderModule(device_,  fragModule, nullptr);
				error = "vkCreatePipelineLayout failed";
				return false;
			}
			VkGraphicsPipelineCreateInfo pipelineInfo{};
			pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
			pipelineInfo.stageCount =2;
			pipelineInfo.pStages = stages;
			pipelineInfo.pVertexInputState = &vertexInput;
			pipelineInfo.pInputAssemblyState = &assembly;
			pipelineInfo.pViewportState = &viewportState;
			pipelineInfo.pRasterizationState = &raster;
			pipelineInfo.pMultisampleState = &multisample;
			pipelineInfo.pColorBlendState = &blend;
			pipelineInfo.pDynamicState = &dynamic;
			pipelineInfo.layout = pipelineLayout_;
			pipelineInfo.renderPass = rendererPass_;
			pipelineInfo.subpass = 0;

			const VkResult result = vkCreateGraphicsPipelines(
				device_, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr,
				&pipeline_);
			vkDestroyShaderModule(device_, vertModule, nullptr);
			vkDestroyShaderModule(device_, vertModule, nullptr);
			if(result != VK_SUCCESS){
				error = "vkCreateGraphicsPipeline failed";
				return false;
			}
		}
		//---------------command pool, buffer and synnchronisation-----------
		{
			VkCommandPoolCreateInfo pool{};
			pool.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
			pool.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
			pool.queueFamilyIndex = graphicsFamily_;
			if(vkCreateCommandPool(device_, &pool, nullptr, &commandPool_) != VK_SUCCESS){
				error = "vkCreateCommandPool failed";
				return false;
			}
			VkCommandBufferAllocateInfo alloc{};
			alloc.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
			alloc.commandPool = commandPool_;
			alloc.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
			alloc.commandBufferCount= 1;
			if(vkAllocateCommandBuffers(device_, &alloc, &commandBuffer_) != VK_SUCCESS){
				error = "vkAllocateCommandBuffers failed";
				return false;
			}
			VkSemaphoreCreateInfo semaphore{};
			semaphore.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
			VkFenceCreateInfo fence{};
			fence.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
			fence.flags = VK_FENCE_CREATE_SIGNALED_BIT;

		 if (vkCreateSemaphore(device_, &semaphore, nullptr, &imageAvailable_) !=
                VK_SUCCESS ||
            vkCreateSemaphore(device_, &semaphore, nullptr, &rendereFininshed_) !=
                VK_SUCCESS ||
            vkCreateFence(device_, &fence, nullptr, &inFlight_) != VK_SUCCESS) {
            error = "failed to create synchronisation objects";
            return false;
        }
		}
		pixels_.resize(static_cast<std::size_t>(frameWidth_) * frameHeight_ * 4);
		return true;
	}

	bool VulkanPresenter::createSwapchain(std::string& error){
		const VkSwapchainKHR old = swapchain_;

		//The raw-handle constructor means thw swapchain can be rebuilt on resize
		//without keeping the vkb::Device around
		auto swapRet = vkb::SwapchainBuilder(physical_, device_, surface_,
				graphicsFamily_, presentFamily_)
			.set_desired_format(
				{VK_FORMAT_B8G8R8A8_UNORM, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR})
			.add_fallback_format(
				{VK_FORMAT_R8G8B8A8_UNORM,
					VK_COLOR_SPACE_SRGB_NONLINEAR_KHR}
			)
			//FIFO is the one present mode guaranteed to exit, and
			// it paces us to the display without tearing.
			.set_desired_present_mode(VK_PRESENT_MODE_FIFO_KHR)
			.set_old_swapchain(old)
			.build();

		if(!swapRet){
			error = "vkb::SwapchainBuilder failed: " + swapRet.error().message();
			return false;
		}
		vkb::Swapchain vkbSwapchain = swapRet.value();

		swapchain_ = vkbSwapchain.swapchain;
		swapchainFormat_ = vkbSwapchain.image_format;
		swapchainExtent_ = vkbSwapchain.extent;

		auto images = vkbSwapchain.get_images();
		auto views = vkbSwapchain.get_image_views();
		if(!images or !views){
			error = "could not get swapchain images";
			return false;
		}
		swapchainImages_ = images.value();
		swapchainViews_ =	views.value();

		///-----------------rendere pass-----------------
		if(rendererPass_ == VK_NULL_HANDLE){
			VkAttachmentDescription color{};
			color.format = swapchainFormat_;
			color.samples = VK_SAMPLE_COUNT_1_BIT;
			color.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
			color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
			color.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
			color.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
			color.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
			color.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

			VkAttachmentReference ref{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};

			VkSubpassDescription subpass{};
			subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
			subpass.colorAttachmentCount =1;
			subpass.pColorAttachments = &ref;

			//The swapchain image is written after the acquire semaphore is
			// signalled, so the pass has to wait for that stage.
			VkSubpassDependency dependency{};
			dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
			dependency.dstSubpass = 0;
			dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
			dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
			dependency.dstAccessMask  = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

			VkRenderPassCreateInfo info{};
			info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
			info.attachmentCount= 1;
			info.pAttachments = &color;
			info.subpassCount = 1;
			info.pSubpasses = &subpass;
			info.dependencyCount = 1;
			info.pDependencies = &dependency;
			if(vkCreateRenderPass(device_, &info, nullptr, &rendererPass_) != VK_SUCCESS){
				error = "vkCreateRenderpass failed";
				return false;
			}
		}

		//---------------one framebuffer per swapchain image------------
		framebuffers_.resize(swapchainViews_.size(), VK_NULL_HANDLE);
		for(std::size_t i{}; i < swapchainViews_.size(); ++i){
			VkImageView attachments[] = {swapchainViews_[i]};
			VkFramebufferCreateInfo info{};
			info.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
			info.renderPass = rendererPass_;
			info.attachmentCount = 1;
			info.pAttachments = attachments;
			info.width = swapchainExtent_.width;
			info.height = swapchainExtent_.height;
			info.layers = 1;
			if(vkCreateFramebuffer(device_, &info, nullptr, &framebuffers_[i]) != VK_SUCCESS){
				error = "vkCrateFramebuffer failed";
				return false;
			}
		}
		return true;
	}
	void VulkanPresenter::destroySwapchain(){
		for(VkFramebuffer framebuffer : framebuffers_){
			vkDestroyFramebuffer(device_, framebuffer, nullptr);
		}
		framebuffers_.clear();
		for(VkImageView view : swapchainViews_){
			vkDestroyImageView(device_, view, nullptr);
		}
		swapchainViews_.clear();
		swapchainImages_.clear();
		if(swapchain_ != VK_NULL_HANDLE){
			vkDestroySwapchainKHR(device_, swapchain_, nullptr);
			swapchain_ = VK_NULL_HANDLE;
		}
	}
	//------------------------------------------------
	// Presetn
	//------------------------------------------------
	void VulkanPresenter::viewportForExtent(VkExtent2D extent, VkViewport& viewport, VkRect2D& scissor) const {
		//Integer scale with letterboxing, exactly like the SDL path, so the two
		//backends look identical.
		int scale =static_cast<int>(std::min(
			extent.width / static_cast<uint32_t>(frameWidth_),
			extent.height / static_cast<uint32_t>(frameHeight_)
		));
		if(scale < 1){
			scale =1;
		}
		const float width = static_cast<float>(frameWidth_ * scale);
		const float height = static_cast<float>(frameHeight_ * scale);
		const float x = (static_cast<float>(extent.width) - width) * 0.5f;
		const float y  = (static_cast<float>(extent.height) - height) * 0.5f;

		viewport.x = x;
		viewport.y = y;
		viewport.width = width;
		viewport.height = height;
		viewport.minDepth = 0.0F;
		viewport.maxDepth = 1.0F;

		scissor.offset = {static_cast<int32_t>(x), static_cast<int32_t>(y)};
		scissor.extent = {static_cast<uint32_t>(width), static_cast<uint32_t>(height)};
	}

	bool VulkanPresenter::present(SDL_Renderer* renderer, SDL_Texture* frame, std::string& error){
		if(!available()){
			error = "presenter is not initialised";
			return false;
		}
		//Wait for previous frame to finish before touching the staging buffer
		//or the command buffer again.
		vkWaitForFences(device_, 1, &inFlight_, VK_TRUE, UINT64_MAX);

		uint32_t imageIndex = 0;
		const VkResult acquired = vkAcquireNextImageKHR(
			device_, swapchain_, UINT64_MAX, imageAvailable_, VK_NULL_HANDLE,
			&imageIndex
		);
		if(acquired == VK_ERROR_OUT_OF_DATE_KHR or acquired == VK_SUBOPTIMAL_KHR){
			//The window changed size; rebuild and try again next frame.
			destroySwapchain();
			if(!createSwapchain(error)){
				return false;
			}
			return true;
		}
		if(acquired != VK_SUCCESS){
			error = "vkAcquireNextImageKHR failed";
			return false;
		}
		vkResetFences(device_, 1, &inFlight_);

		///-----------------copy the game frame out of the sDL texture-------
		SDL_SetRenderTarget(renderer, frame);
		const int rc = SDL_RenderReadPixels(renderer, nullptr,
			SDL_PIXELFORMAT_ABGR8888, pixels_.data(), frameWidth_ * 4);
		SDL_SetRenderTarget(renderer, nullptr);
		if(rc != 0){
			error = std::string("SDL_RendererReadPixels failed: ") + SDL_GetError();
			return false;
		}
		std::memcpy(stagingMapped_, pixels_.data(), pixels_.size());
		//---------------record---------------------------------
		vkResetCommandBuffer(commandBuffer_, 0);

		VkCommandBufferBeginInfo begin{};
		begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
		begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
		vkBeginCommandBuffer(commandBuffer_, &begin);

		VkBufferImageCopy region{};
		region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
		region.imageExtent = {static_cast<uint32_t>(frameWidth_),
			static_cast<uint32_t>(frameHeight_), 1};

		vkCmdCopyBufferToImage(commandBuffer_, staging_,
			frameImage_, VK_IMAGE_LAYOUT_GENERAL, 1, &region);

		///The copy must finish before the fragment shader samples the image.
		VkMemoryBarrier barrier{};
		barrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
		barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
		barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
		vkCmdPipelineBarrier(commandBuffer_, VK_PIPELINE_STAGE_TRANSFER_BIT,
			VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 1, &barrier, 0, nullptr, 0, nullptr);

		VkClearValue clear{};
		clear.color = {{0.0F, 0.0F, 0.0F, 1.0F}};

		VkRenderPassBeginInfo pass{};
		pass.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
		pass.renderPass = rendererPass_;
		pass.framebuffer = framebuffers_[imageIndex];
		pass.renderArea = {{0, 0}, swapchainExtent_};
		pass.clearValueCount = 1;
		pass.pClearValues = &clear;
		vkCmdBeginRenderPass(commandBuffer_, &pass, VK_SUBPASS_CONTENTS_INLINE);

		VkViewport viewport{};
		VkRect2D scissor{};
		viewportForExtent(swapchainExtent_, viewport, scissor);
		vkCmdSetViewport(commandBuffer_, 0, 1, &viewport);
		vkCmdSetScissor(commandBuffer_, 0, 1, &scissor);

		vkCmdBindPipeline(commandBuffer_, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline_);
		vkCmdBindDescriptorSets(commandBuffer_,VK_PIPELINE_BIND_POINT_GRAPHICS ,
						pipelineLayout_, 0, 1, &descriptorSet_, 0, nullptr);
		vkCmdDraw(commandBuffer_, 3, 1, 0, 0); // the generated full-screen triangle

		vkCmdEndRenderPass(commandBuffer_);
		if(vkEndCommandBuffer(commandBuffer_) != VK_SUCCESS){
			error = "vkEndCommandBuffer failed";
			return false;
		}

		///----submit and present----------------------
		VkSemaphore waitSemaphores[] = {imageAvailable_};
		VkPipelineStageFlags waitStages[] = {
			VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT
		};
		VkSemaphore signalSemaphores[] = {rendereFininshed_};

		VkSubmitInfo  submit{};
		submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
		submit.waitSemaphoreCount =1 ;
		submit.pWaitSemaphores = waitSemaphores;
		submit.pWaitDstStageMask = waitStages;
		submit.commandBufferCount = 1;
		submit.pCommandBuffers = &commandBuffer_;
		submit.signalSemaphoreCount = 1;
		submit.pSignalSemaphores = signalSemaphores;
		if(vkQueueSubmit(graphicsQueue_, 1, &submit, inFlight_) != VK_SUCCESS){
			error = "vkQueueSubmit failed";
			return false;
		}

		VkPresentInfoKHR presentInfo{};
		presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
		presentInfo.waitSemaphoreCount = 1;
		presentInfo.pWaitSemaphores = signalSemaphores;
		presentInfo.swapchainCount = 1;
		presentInfo.pSwapchains = &swapchain_;
		presentInfo.pImageIndices = &imageIndex;

		const VkResult presented = vkQueuePresentKHR(presentQueue_, &presentInfo);
		if(presented == VK_ERROR_OUT_OF_DATE_KHR or presented == VK_SUBOPTIMAL_KHR){
			destroySwapchain();
			if(!createSwapchain(error)){
				return false;
			}
		}else if(presented != VK_SUCCESS){
			error = "vkQueuePresetnKHR failed";
			return false;
		}
		return true;
	}

	//------------------------------------------------------
	// Teardown
	//------------------------------------------------------
	void VulkanPresenter::shutdown(){
		if(device_ != VK_NULL_HANDLE){
			vkDeviceWaitIdle(device_);

			if(stagingMapped_ != nullptr){
				vkUnmapMemory(device_, stagingMemory_);
				stagingMapped_ = nullptr;
			}
			if(staging_ != VK_NULL_HANDLE){
				vkDestroyBuffer(device_, staging_, nullptr);
				staging_ = VK_NULL_HANDLE;
			}
			if(stagingMemory_ != VK_NULL_HANDLE){
				vkFreeMemory(device_, stagingMemory_, nullptr);
				stagingMemory_ = VK_NULL_HANDLE;
			}
			if(sampler_ != VK_NULL_HANDLE){
				vkDestroySampler(device_, sampler_, nullptr);
				sampler_ = VK_NULL_HANDLE;
			}
			if(frameView_ != VK_NULL_HANDLE){
				vkDestroyImageView(device_, frameView_, nullptr);
				frameView_ = VK_NULL_HANDLE;
			}
			if(frameImage_ != VK_NULL_HANDLE){
				vkDestroyImage(device_, frameImage_, nullptr);
				frameImage_ = VK_NULL_HANDLE;
			}
			if(frameMemory_ != VK_NULL_HANDLE){
				vkFreeMemory(device_, frameMemory_, nullptr);
				frameMemory_ = VK_NULL_HANDLE;
			}
			if(descriptorPool_ != VK_NULL_HANDLE){
				vkDestroyDescriptorPool(device_, descriptorPool_, nullptr);
				descriptorPool_ = VK_NULL_HANDLE;
			}
			if(descriptorLayout_ != VK_NULL_HANDLE){
				vkDestroyDescriptorSetLayout(device_, descriptorLayout_, nullptr);
				descriptorLayout_ = VK_NULL_HANDLE;
			}
			if(pipeline_ != VK_NULL_HANDLE){
				vkDestroyPipeline(device_, pipeline_, nullptr);
				pipeline_ = VK_NULL_HANDLE;
			}
			if(pipelineLayout_ != VK_NULL_HANDLE){
				vkDestroyPipelineLayout(device_, pipelineLayout_, nullptr);
				pipelineLayout_ = VK_NULL_HANDLE;
			}
			if(inFlight_ != VK_NULL_HANDLE){
				vkDestroyFence(device_, inFlight_, nullptr);
				inFlight_ = VK_NULL_HANDLE;
			}
			if(imageAvailable_ != VK_NULL_HANDLE){
				vkDestroySemaphore(device_, imageAvailable_, nullptr);
				imageAvailable_ = VK_NULL_HANDLE;
			}
			if(rendereFininshed_ != VK_NULL_HANDLE){
				vkDestroySemaphore(device_, rendereFininshed_, nullptr);
				rendereFininshed_ = VK_NULL_HANDLE;
			}
			if(commandPool_ != VK_NULL_HANDLE){
				vkDestroyCommandPool(device_, commandPool_, nullptr);
				commandPool_ = VK_NULL_HANDLE;
			}
			destroySwapchain();
			if(rendererPass_ != VK_NULL_HANDLE){
				vkDestroyRenderPass(device_, rendererPass_, nullptr);
				rendererPass_ = VK_NULL_HANDLE;
			}
			vkDestroyDevice(device_, nullptr);
			device_ = VK_NULL_HANDLE;
		}
		if(surface_ != VK_NULL_HANDLE and instance_ != VK_NULL_HANDLE){
			vkDestroySurfaceKHR(instance_, surface_, nullptr);
			surface_  = VK_NULL_HANDLE;
		}
		if(instance_ != VK_NULL_HANDLE){
			vkDestroyInstance(instance_, nullptr);
			instance_ = VK_NULL_HANDLE;
		}
	}
} //namespace mario
