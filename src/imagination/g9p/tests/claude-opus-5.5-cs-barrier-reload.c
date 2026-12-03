/*
 * Copyright 2026 OrchardLinux
 * SPDX-License-Identifier: MIT
 *
 * A GPU culling pass's bookkeeping across compute-to-compute barriers: each object moves
 * its count from its old bucket to its new one (atomics) and stores its new bucket. Several
 * frames per command buffer, so the dispatches share a job unless the barrier splits it;
 * with G9P_NATIVE_CS_BARRIER=1 (the in-job fence records) later dispatches read stale
 * object states and the counts drift from the stored buckets (Comet Night's instanceCount
 * 0xffffffff).
 *
 *   glslangValidator -V -o lod.spv claude-opus-5.5-cs-barrier-reload.comp
 *   glslangValidator -V -o lodf.spv claude-opus-5.5-cs-barrier-reload-frame.comp
 *   clang --target=aarch64-unknown-linux-gnu --sysroot=SYSROOT -fuse-ld=lld -o lodrun \
 *         claude-opus-5.5-cs-barrier-reload.c -lvulkan
 *   ./lodrun lod.spv lodf.spv 4000 8 10    (objects, frames per command buffer, submits)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vulkan.h>
#define CK(x) do { VkResult r_ = (x); if (r_) { fprintf(stderr, "%s = %d line %d\n", #x, r_, __LINE__); exit(1); } } while (0)
#define WORDS (64 + 65536)
static VkDevice dev;
static uint32_t *rd(const char *p, long *sz) { FILE *f = fopen(p, "rb"); fseek(f, 0, SEEK_END); *sz = ftell(f); rewind(f); uint32_t *c = malloc(*sz); fread(c, 1, *sz, f); fclose(f); return c; }
static VkPipeline mk(VkPipelineLayout pl, const char *path)
{
   long sz; uint32_t *code = rd(path, &sz); VkShaderModule sm; VkPipeline p;
   CK(vkCreateShaderModule(dev, &(VkShaderModuleCreateInfo){ .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = sz, .pCode = code }, NULL, &sm));
   CK(vkCreateComputePipelines(dev, 0, 1, &(VkComputePipelineCreateInfo){ .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
      .stage = { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = sm, .pName = "main" }, .layout = pl }, NULL, &p));
   return p;
}
static void bar(VkCommandBuffer cb)
{
   vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_HOST_BIT, 0, 1,
      &(VkMemoryBarrier){ .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT, .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT | VK_ACCESS_HOST_READ_BIT }, 0, NULL, 0, NULL);
}
/* lodrun LOD.spv FRAME.spv N FRAMES_PER_CMDBUF SUBMITS */
int main(int argc, char **argv)
{
   if (argc < 6) return 2;
   uint32_t n = atoi(argv[3]), per = atoi(argv[4]), subs = atoi(argv[5]), groups = (n + 63) / 64;
   VkInstance inst;
   CK(vkCreateInstance(&(VkInstanceCreateInfo){ .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
      .pApplicationInfo = &(VkApplicationInfo){ .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .apiVersion = VK_API_VERSION_1_1 } }, NULL, &inst));
   uint32_t cnt = 1; VkPhysicalDevice pd; vkEnumeratePhysicalDevices(inst, &cnt, &pd);
   float pr = 1;
   CK(vkCreateDevice(pd, &(VkDeviceCreateInfo){ .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .queueCreateInfoCount = 1,
      .pQueueCreateInfos = &(VkDeviceQueueCreateInfo){ .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueCount = 1, .pQueuePriorities = &pr } }, NULL, &dev));
   VkQueue q; vkGetDeviceQueue(dev, 0, 0, &q);
   VkBuffer buf;
   CK(vkCreateBuffer(dev, &(VkBufferCreateInfo){ .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = WORDS * 4, .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT }, NULL, &buf));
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
      .pushConstantRangeCount = 1, .pPushConstantRanges = &(VkPushConstantRange){ VK_SHADER_STAGE_COMPUTE_BIT, 0, 4 } }, NULL, &pl));
   VkPipeline plod = mk(pl, argv[1]), pfr = mk(pl, argv[2]);
   VkDescriptorPool dp;
   CK(vkCreateDescriptorPool(dev, &(VkDescriptorPoolCreateInfo){ .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 1, .poolSizeCount = 1,
      .pPoolSizes = &(VkDescriptorPoolSize){ VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1 } }, NULL, &dp));
   VkDescriptorSet ds;
   CK(vkAllocateDescriptorSets(dev, &(VkDescriptorSetAllocateInfo){ .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = dp, .descriptorSetCount = 1, .pSetLayouts = &dsl }, &ds));
   vkUpdateDescriptorSets(dev, 1, &(VkWriteDescriptorSet){ .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = ds, .descriptorCount = 1,
      .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &(VkDescriptorBufferInfo){ buf, 0, VK_WHOLE_SIZE } }, 0, NULL);
   VkCommandPool cp; VkCommandBuffer cb;
   CK(vkCreateCommandPool(dev, &(VkCommandPoolCreateInfo){ .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO }, NULL, &cp));
   CK(vkAllocateCommandBuffers(dev, &(VkCommandBufferAllocateInfo){ .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = cp, .commandBufferCount = 1 }, &cb));
   CK(vkBeginCommandBuffer(cb, &(VkCommandBufferBeginInfo){ .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO }));
   vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pl, 0, 1, &ds, 0, NULL);
   vkCmdPushConstants(cb, pl, VK_SHADER_STAGE_COMPUTE_BIT, 0, 4, &n);
   for (uint32_t i = 0; i < per; i++) {
      vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pfr); vkCmdDispatch(cb, 1, 1, 1); bar(cb);
      vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, plod); vkCmdDispatch(cb, groups, 1, 1); bar(cb);
   }
   CK(vkEndCommandBuffer(cb));
   VkFence fe; CK(vkCreateFence(dev, &(VkFenceCreateInfo){ .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO }, NULL, &fe));
   memset(c, 0, WORDS * 4); c[0] = n;
   int bad = 0;
   for (uint32_t s = 0; s < subs; s++) {
      CK(vkResetFences(dev, 1, &fe));
      CK(vkQueueSubmit(q, 1, &(VkSubmitInfo){ .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cb }, fe));
      CK(vkWaitForFences(dev, 1, &fe, 1, 10000000000ull));
      uint32_t hist[8] = { 0 }, sum = 0, oob = 0;
      for (uint32_t g = 0; g < n; g++) { if (c[64 + g] < 8) hist[c[64 + g]]++; else oob++; }
      int ok = !oob;
      for (int k = 0; k < 8; k++) { ok &= hist[k] == c[k]; sum += c[k]; }
      if (!ok || s == subs - 1)
         printf("%s submit %u frame %u: counts %d %d %d %d %d %d %d %d hist %u %u %u %u %u %u %u %u sum %u oob %u\n", ok ? "ok" : "MISMATCH", s, c[8],
                c[0], c[1], c[2], c[3], c[4], c[5], c[6], c[7], hist[0], hist[1], hist[2], hist[3], hist[4], hist[5], hist[6], hist[7], sum, oob);
      if (!ok) { bad++; for (int k = 0; k < 8; k++) c[k] = hist[k]; }
   }
   printf("%s: %d bad submits of %u\n", bad ? "FAIL" : "PASS", bad, subs);
   return !!bad;
}
