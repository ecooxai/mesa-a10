/*
 * Copyright 2026 OrchardLinux
 * SPDX-License-Identifier: MIT
 *
 * vkCmdDispatchIndirect with arguments a dispatch earlier in the same compute pass writes
 * (zero counts included): each case checks the invocation count, gl_NumWorkGroups and the
 * largest workgroup ID. Before g9p_patch_dispatches() every case ran one workgroup.
 *
 *   glslangValidator -V --vn ind_w_spv -o ind_w_spv.h claude-opus-5.5-indirect-dispatch-write.comp
 *   glslangValidator -V --vn ind_c_spv -o ind_c_spv.h claude-opus-5.5-indirect-dispatch-count.comp
 *   clang --target=aarch64-unknown-linux-gnu --sysroot=SYSROOT -fuse-ld=lld -o indrun \
 *         claude-opus-5.5-indirect-dispatch.c -lvulkan
 *   PVR_I_WANT_A_BROKEN_VULKAN_DRIVER=1 VK_DRIVER_FILES=.../icd.json ./indrun
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vulkan.h>
#include "ind_w_spv.h"
#include "ind_c_spv.h"
#define CK(x) do { VkResult r_ = (x); if (r_) { fprintf(stderr, "%s = %d line %d\n", #x, r_, __LINE__); exit(1); } } while (0)
static VkDevice dev;
static VkPipeline mk(VkPipelineLayout pl, const uint32_t *code, size_t sz)
{
   VkShaderModule sm; VkPipeline p;
   CK(vkCreateShaderModule(dev, &(VkShaderModuleCreateInfo){ .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = sz, .pCode = code }, NULL, &sm));
   CK(vkCreateComputePipelines(dev, 0, 1, &(VkComputePipelineCreateInfo){ .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
      .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = sm, .pName = "main" }, .layout = pl }, NULL, &p));
   return p;
}
int main(void)
{
   VkInstance inst;
   CK(vkCreateInstance(&(VkInstanceCreateInfo){ .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
      .pApplicationInfo = &(VkApplicationInfo){ .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .apiVersion = VK_API_VERSION_1_1 } }, NULL, &inst));
   uint32_t cnt = 1; VkPhysicalDevice pd; vkEnumeratePhysicalDevices(inst, &cnt, &pd);
   float pr = 1;
   CK(vkCreateDevice(pd, &(VkDeviceCreateInfo){ .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .queueCreateInfoCount = 1,
      .pQueueCreateInfos = &(VkDeviceQueueCreateInfo){ .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueCount = 1, .pQueuePriorities = &pr } }, NULL, &dev));
   VkQueue q; vkGetDeviceQueue(dev, 0, 0, &q);
   VkBuffer buf;
   CK(vkCreateBuffer(dev, &(VkBufferCreateInfo){ .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = 4096,
      .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT }, NULL, &buf));
   VkMemoryRequirements req; vkGetBufferMemoryRequirements(dev, buf, &req);
   VkPhysicalDeviceMemoryProperties mp; vkGetPhysicalDeviceMemoryProperties(pd, &mp);
   uint32_t mt = 0;
   while (!((req.memoryTypeBits >> mt) & 1) || (mp.memoryTypes[mt].propertyFlags & 6) != 6) mt++;
   VkDeviceMemory mem;
   CK(vkAllocateMemory(dev, &(VkMemoryAllocateInfo){ .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = req.size, .memoryTypeIndex = mt }, NULL, &mem));
   CK(vkBindBufferMemory(dev, buf, mem, 0));
   uint32_t *c; CK(vkMapMemory(dev, mem, 0, VK_WHOLE_SIZE, 0, (void **)&c));
   VkDescriptorSetLayout dsl;
   CK(vkCreateDescriptorSetLayout(dev, &(VkDescriptorSetLayoutCreateInfo){ .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 1,
      .pBindings = &(VkDescriptorSetLayoutBinding){ 0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT } }, NULL, &dsl));
   VkPipelineLayout pl;
   CK(vkCreatePipelineLayout(dev, &(VkPipelineLayoutCreateInfo){ .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1, .pSetLayouts = &dsl,
      .pushConstantRangeCount = 1, .pPushConstantRanges = &(VkPushConstantRange){ VK_SHADER_STAGE_COMPUTE_BIT, 0, 12 } }, NULL, &pl));
   VkPipeline pw = mk(pl, ind_w_spv, sizeof(ind_w_spv)), pc = mk(pl, ind_c_spv, sizeof(ind_c_spv));
   VkDescriptorPool dp;
   CK(vkCreateDescriptorPool(dev, &(VkDescriptorPoolCreateInfo){ .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 1, .poolSizeCount = 1,
      .pPoolSizes = &(VkDescriptorPoolSize){ VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1 } }, NULL, &dp));
   VkDescriptorSet ds;
   CK(vkAllocateDescriptorSets(dev, &(VkDescriptorSetAllocateInfo){ .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = dp, .descriptorSetCount = 1, .pSetLayouts = &dsl }, &ds));
   vkUpdateDescriptorSets(dev, 1, &(VkWriteDescriptorSet){ .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = ds, .descriptorCount = 1,
      .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &(VkDescriptorBufferInfo){ buf, 0, VK_WHOLE_SIZE } }, 0, NULL);
   VkCommandPool cp;
   CK(vkCreateCommandPool(dev, &(VkCommandPoolCreateInfo){ .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT }, NULL, &cp));
   VkFence fe; CK(vkCreateFence(dev, &(VkFenceCreateInfo){ .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO }, NULL, &fe));
   const uint32_t cases[][3] = { {1,1,1}, {5,1,1}, {3,2,2}, {0,1,1}, {7,0,3}, {37,1,1}, {300,1,1} };
   int fails = 0;
   for (unsigned t = 0; t < sizeof(cases) / sizeof(cases[0]); t++) {
      VkCommandBuffer cb;
      CK(vkAllocateCommandBuffers(dev, &(VkCommandBufferAllocateInfo){ .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = cp, .commandBufferCount = 1 }, &cb));
      CK(vkBeginCommandBuffer(cb, &(VkCommandBufferBeginInfo){ .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO }));
      vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pl, 0, 1, &ds, 0, NULL);
      vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pw);
      vkCmdPushConstants(cb, pl, VK_SHADER_STAGE_COMPUTE_BIT, 0, 12, cases[t]);
      vkCmdDispatch(cb, 1, 1, 1);
      vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_DRAW_INDIRECT_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1,
         &(VkMemoryBarrier){ .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT, .dstAccessMask = VK_ACCESS_INDIRECT_COMMAND_READ_BIT | VK_ACCESS_SHADER_READ_BIT }, 0, NULL, 0, NULL);
      vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pc);
      vkCmdDispatchIndirect(cb, buf, 64);
      vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1,
         &(VkMemoryBarrier){ .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT, .dstAccessMask = VK_ACCESS_HOST_READ_BIT }, 0, NULL, 0, NULL);
      CK(vkEndCommandBuffer(cb));
      memset(c, 0, 4096);
      c[16] = 9; c[17] = 9; c[18] = 9; /* stale values the dispatch must not use */
      CK(vkResetFences(dev, 1, &fe));
      CK(vkQueueSubmit(q, 1, &(VkSubmitInfo){ .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cb }, fe));
      CK(vkWaitForFences(dev, 1, &fe, 1, 10000000000ull));
      const uint32_t *g = cases[t], tot = g[0] * g[1] * g[2];
      int ok = c[0] == tot * 64 && (!tot || (c[1] == g[0] && c[2] == g[1] && c[3] == g[2] &&
               c[4] == g[0] - 1 && c[5] == g[1] - 1 && c[6] == g[2] - 1));
      printf("%s %ux%ux%u: invocations %u (want %u) numwg %u %u %u maxid %u %u %u\n", ok ? "PASS" : "FAIL",
             g[0], g[1], g[2], c[0], tot * 64, c[1], c[2], c[3], c[4], c[5], c[6]);
      fails += !ok;
      vkFreeCommandBuffers(dev, cp, 1, &cb);
   }
   printf("%s %d failures\n", fails ? "FAIL" : "PASS", fails);
   return !!fails;
}
