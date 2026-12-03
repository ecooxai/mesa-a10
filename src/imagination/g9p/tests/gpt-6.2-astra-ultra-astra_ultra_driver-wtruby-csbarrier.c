/*
 * SPDX-License-Identifier: MIT
 *
 * Native Vulkan regression for a storage write consumed by the next compute
 * dispatch. Build csbarrier_spv.h from the companion .comp using
 * glslangValidator -V --vn csbarrier_spv -o csbarrier_spv.h shader.comp
 */
#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <vulkan/vulkan.h>

#include "csbarrier_spv.h"

#define CHECK(call) do {                                                   \
   VkResult result = (call);                                               \
   if (result != VK_SUCCESS) {                                             \
      fprintf(stderr, "%s returned %d at line %d\n", #call, result, __LINE__); \
      exit(EXIT_FAILURE);                                                  \
   }                                                                       \
} while (0)

struct storage_word {
   VkBuffer buffer;
   VkDeviceMemory memory;
   uint32_t *map;
};

static struct storage_word
create_word(VkDevice device, const VkPhysicalDeviceMemoryProperties *properties)
{
   struct storage_word word = {0};
   const VkBufferCreateInfo create = {
      .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
      .size = sizeof(uint32_t),
      .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
      .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
   };
   CHECK(vkCreateBuffer(device, &create, NULL, &word.buffer));
   VkMemoryRequirements req;
   vkGetBufferMemoryRequirements(device, word.buffer, &req);
   const VkMemoryPropertyFlags wanted = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                                        VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
   uint32_t index = 0;
   for (; index < properties->memoryTypeCount; index++) {
      if ((req.memoryTypeBits & (UINT32_C(1) << index)) &&
          (properties->memoryTypes[index].propertyFlags & wanted) == wanted)
         break;
   }
   if (index == properties->memoryTypeCount) {
      fprintf(stderr, "No coherent host-visible storage buffer memory type\n");
      exit(EXIT_FAILURE);
   }
   const VkMemoryAllocateInfo allocate = {
      .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
      .allocationSize = req.size,
      .memoryTypeIndex = index,
   };
   CHECK(vkAllocateMemory(device, &allocate, NULL, &word.memory));
   CHECK(vkBindBufferMemory(device, word.buffer, word.memory, 0));
   void *map;
   CHECK(vkMapMemory(device, word.memory, 0, VK_WHOLE_SIZE, 0, &map));
   word.map = map;
   return word;
}

static void
barrier(VkCommandBuffer cmd, VkBuffer buffer, VkPipelineStageFlags dst_stage,
        VkAccessFlags dst_access)
{
   const VkBufferMemoryBarrier dependency = {
      .sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,
      .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT,
      .dstAccessMask = dst_access,
      .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
      .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
      .buffer = buffer,
      .size = VK_WHOLE_SIZE,
   };
   vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, dst_stage,
                        0, 0, NULL, 1, &dependency, 0, NULL);
}

static uint32_t
transform(uint32_t value)
{
   return value * UINT32_C(1664525) + UINT32_C(1013904223);
}

int
main(void)
{
   VkInstance instance;
   const VkInstanceCreateInfo instance_info = {
      .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
      .pApplicationInfo = &(VkApplicationInfo){
         .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
         .pApplicationName = "A10 sequential compute",
         .apiVersion = VK_API_VERSION_1_1,
      },
   };
   CHECK(vkCreateInstance(&instance_info, NULL, &instance));

   uint32_t device_count = 0;
   CHECK(vkEnumeratePhysicalDevices(instance, &device_count, NULL));
   if (device_count != 1) {
      fprintf(stderr, "Select the staged ICD with exactly one physical device (found %u)\n",
              device_count);
      return EXIT_FAILURE;
   }
   VkPhysicalDevice physical;
   CHECK(vkEnumeratePhysicalDevices(instance, &device_count, &physical));
   VkPhysicalDeviceProperties prop;
   vkGetPhysicalDeviceProperties(physical, &prop);
   printf("Vulkan device %s\n", prop.deviceName);
   uint32_t families = 0;
   vkGetPhysicalDeviceQueueFamilyProperties(physical, &families, NULL);
   VkQueueFamilyProperties *family = calloc(families, sizeof(*family));
   if (!family)
      return EXIT_FAILURE;
   vkGetPhysicalDeviceQueueFamilyProperties(physical, &families, family);
   uint32_t index = 0;
   while (index < families && !(family[index].queueFlags & VK_QUEUE_COMPUTE_BIT))
      index++;
   free(family);
   if (index == families)
      return EXIT_FAILURE;

   const float priority = 1.0f;
   const VkDeviceQueueCreateInfo queue_info = {
      .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
      .queueFamilyIndex = index, .queueCount = 1, .pQueuePriorities = &priority,
   };
   VkDevice device;
   CHECK(vkCreateDevice(physical, &(VkDeviceCreateInfo){
      .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
      .queueCreateInfoCount = 1, .pQueueCreateInfos = &queue_info,
   }, NULL, &device));
   VkQueue queue;
   vkGetDeviceQueue(device, index, 0, &queue);
   VkPhysicalDeviceMemoryProperties mem;
   vkGetPhysicalDeviceMemoryProperties(physical, &mem);
   struct storage_word words[3];
   for (unsigned i = 0; i < 3; i++)
      words[i] = create_word(device, &mem);

   VkDescriptorSetLayoutBinding bindings[2];
   for (unsigned i = 0; i < 2; i++)
      bindings[i] = (VkDescriptorSetLayoutBinding){
         .binding = i, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
         .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
      };
   VkDescriptorSetLayout sets_layout;
   CHECK(vkCreateDescriptorSetLayout(device, &(VkDescriptorSetLayoutCreateInfo){
      .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
      .bindingCount = 2, .pBindings = bindings,
   }, NULL, &sets_layout));
   VkPipelineLayout layout;
   CHECK(vkCreatePipelineLayout(device, &(VkPipelineLayoutCreateInfo){
      .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
      .setLayoutCount = 1, .pSetLayouts = &sets_layout,
   }, NULL, &layout));
   VkShaderModule shader;
   CHECK(vkCreateShaderModule(device, &(VkShaderModuleCreateInfo){
      .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
      .codeSize = sizeof(csbarrier_spv), .pCode = csbarrier_spv,
   }, NULL, &shader));
   VkPipeline pipeline;
   CHECK(vkCreateComputePipelines(device, VK_NULL_HANDLE, 1,
      &(VkComputePipelineCreateInfo){
         .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
         .stage = {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = shader, .pName = "main",
         },
         .layout = layout,
      }, NULL, &pipeline));
   VkDescriptorPool pool;
   const VkDescriptorPoolSize pool_size = {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 4};
   CHECK(vkCreateDescriptorPool(device, &(VkDescriptorPoolCreateInfo){
      .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 2,
      .poolSizeCount = 1, .pPoolSizes = &pool_size,
   }, NULL, &pool));
   VkDescriptorSet sets[2];
   const VkDescriptorSetLayout layouts[] = {sets_layout, sets_layout};
   CHECK(vkAllocateDescriptorSets(device, &(VkDescriptorSetAllocateInfo){
      .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = pool,
      .descriptorSetCount = 2, .pSetLayouts = layouts,
   }, sets));
   for (unsigned pass = 0; pass < 2; pass++) {
      for (unsigned binding = 0; binding < 2; binding++) {
         const VkDescriptorBufferInfo info = {
            .buffer = words[pass + binding].buffer, .range = sizeof(uint32_t),
         };
         const VkWriteDescriptorSet write = {
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = sets[pass],
            .dstBinding = binding, .descriptorCount = 1,
            .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &info,
         };
         vkUpdateDescriptorSets(device, 1, &write, 0, NULL);
      }
   }

   VkCommandPool cmd_pool;
   CHECK(vkCreateCommandPool(device, &(VkCommandPoolCreateInfo){
      .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .queueFamilyIndex = index,
   }, NULL, &cmd_pool));
   VkCommandBuffer cmd;
   CHECK(vkAllocateCommandBuffers(device, &(VkCommandBufferAllocateInfo){
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = cmd_pool,
      .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1,
   }, &cmd));
   CHECK(vkBeginCommandBuffer(cmd, &(VkCommandBufferBeginInfo){
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
   }));
   vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
   for (unsigned pass = 0; pass < 2; pass++) {
      vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, layout, 0, 1,
                              &sets[pass], 0, NULL);
      vkCmdDispatch(cmd, 1, 1, 1);
      if (pass == 0)
         barrier(cmd, words[1].buffer, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                 VK_ACCESS_SHADER_READ_BIT);
   }
   for (unsigned i = 1; i < 3; i++)
      barrier(cmd, words[i].buffer, VK_PIPELINE_STAGE_HOST_BIT, VK_ACCESS_HOST_READ_BIT);
   CHECK(vkEndCommandBuffer(cmd));
   VkFence fence;
   CHECK(vkCreateFence(device, &(VkFenceCreateInfo){
      .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
   }, NULL, &fence));
   bool passed = true;
   for (uint32_t round = 1; round <= 8; round++) {
      uint32_t input = round * UINT32_C(2654435761);
      uint32_t first = transform(input), second = transform(first);
      *words[0].map = input;
      *words[1].map = ~first;
      *words[2].map = ~second;
      CHECK(vkResetFences(device, 1, &fence));
      CHECK(vkQueueSubmit(queue, 1, &(VkSubmitInfo){
         .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cmd,
      }, fence));
      CHECK(vkWaitForFences(device, 1, &fence, VK_TRUE, UINT64_C(10000000000)));
      if (*words[1].map != first || *words[2].map != second) {
         fprintf(stderr, "Round %u expected %08" PRIx32 " %08" PRIx32
                 " observed %08" PRIx32 " %08" PRIx32 "\n",
                 round, first, second, *words[1].map, *words[2].map);
         passed = false;
         break;
      }
   }
   vkDestroyFence(device, fence, NULL);
   vkDestroyCommandPool(device, cmd_pool, NULL);
   vkDestroyDescriptorPool(device, pool, NULL);
   vkDestroyPipeline(device, pipeline, NULL);
   vkDestroyShaderModule(device, shader, NULL);
   vkDestroyPipelineLayout(device, layout, NULL);
   vkDestroyDescriptorSetLayout(device, sets_layout, NULL);
   for (unsigned i = 0; i < 3; i++) {
      vkUnmapMemory(device, words[i].memory);
      vkDestroyBuffer(device, words[i].buffer, NULL);
      vkFreeMemory(device, words[i].memory, NULL);
   }
   vkDestroyDevice(device, NULL);
   vkDestroyInstance(instance, NULL);
   if (passed)
      puts("PASS 16/16 GPU producer and consumer results in eight fenced submissions");
   return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}
