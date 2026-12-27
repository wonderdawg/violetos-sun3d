/* Sunslip's recorded frame: one compute step for the ground, then one tiled
 * pass, nearest and most solid things first and ink and lettering last. */
#include "../game-kit/vg_vulkan.h"
#include "regions.h"
#include "columns_comp.h"
#include "ground_vert.h"
#include "ground_frag.h"
#include "solid_vert.h"
#include "solid_frag.h"
#include "cloud_vert.h"
#include "puff_vert.h"
#include "cloud_frag.h"
#include "fire_frag.h"
#include "ball_frag.h"
#include "plume_vert.h"
#include "plume_frag.h"
#include "sky_vert.h"
#include "sky_frag.h"
#include "moon_frag.h"
#include "ink_vert.h"
#include "ink_frag.h"
#include "sheet_vert.h"
#include "sheet_frag.h"
#define COLOUR VK_FORMAT_B8G8R8A8_UNORM
#define DEPTH VK_FORMAT_D32_SFLOAT
static VkImage depth, steps, dyes;
static VkImageView depth_view, steps_view, dyes_view;
static VkPipelineLayout layout;
static VkDescriptorSet set;
static VkPipeline columns, pipe[D_COUNT];

void vg_setup(void) {
  depth = vg_private_image(VG_W, VG_H, DEPTH, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, &depth_view);
  /* The ground's working tables: only the GPU touches them. */
  enum { KEPT = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT };
  steps = vg_private_image(VG_W, ROWS, VK_FORMAT_R32_SFLOAT, KEPT, &steps_view);
  dyes = vg_private_image(VG_W, ROWS * 4, VK_FORMAT_R8G8B8A8_UNORM, KEPT, &dyes_view);
  enum { C = VK_SHADER_STAGE_COMPUTE_BIT, V = VK_SHADER_STAGE_VERTEX_BIT, F = VK_SHADER_STAGE_FRAGMENT_BIT };
  VkSampler nearest = vg_sampler(VK_FILTER_NEAREST, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE);
  VkSampler smooth = vg_sampler(VK_FILTER_LINEAR, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE);
#define FIXED(slot, r, type_, stages_) {.binding = slot, .type = type_, .stages = stages_, .range = VG_ARENA_RANGE, .offset = vg_regions[r].offset, .bytes = vg_regions[r].bytes}
#define LIST(slot, r, stages_) FIXED(slot, r, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, stages_)
#define TABLE(slot, view_, stages_) {.binding = slot, .type = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, .stages = stages_, .view = view_, .layout = VK_IMAGE_LAYOUT_GENERAL}
#define PICTURE(slot, view_, sampler_, stages_) {.binding = slot, .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .stages = stages_, .view = view_, .sampler = sampler_, .layout = VK_IMAGE_LAYOUT_GENERAL}
  VkDescriptorSetLayout sl;
  set = vg_set((VgBinding[]){
      FIXED(0, R_VIEW, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, C | V | F), FIXED(1, R_ROWS, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, C | V),
      PICTURE(2, vg_region_view(R_HEIGHTS), nearest, C | V), PICTURE(3, vg_region_view(R_SHADES), nearest, C),
      TABLE(4, steps_view, C), TABLE(5, dyes_view, C), LIST(6, R_QUADS, V), PICTURE(7, vg_region_view(R_INKS), nearest, V),
      LIST(8, R_PUFFS, V), LIST(9, R_GAS, V), LIST(10, R_SHEETS, V), LIST(11, R_LETTERS, F),
      PICTURE(12, steps_view, nearest, F), PICTURE(13, dyes_view, smooth, F), PICTURE(14, vg_region_view(R_TONES), nearest, F),
      PICTURE(15, vg_region_view(R_ROCK), vg_sampler(VK_FILTER_LINEAR, VK_SAMPLER_ADDRESS_MODE_REPEAT), F)}, 16, &sl);
  layout = vg_layout(&sl, 1, 0, 0);
  columns = vg_compute(VG_SHADER(columns_comp), layout);

  static const int32_t one = 1;
  static const VkSpecializationMapEntry entry = {0, 0, 4};
  static const VkSpecializationInfo variant = {1, &entry, 4, &one};
  VkShaderModule sky = VG_SHADER(sky_vert), puff = VG_SHADER(puff_vert), ink = VG_SHADER(ink_vert), ink_colour = VG_SHADER(ink_frag);
  /* Nearer is larger, so tests run the other way round and an equal, later face wins. */
#define DRAW(vs, fs, ...) vg_pipeline(&(VgPipeline){.vertex = vs, .fragment = fs, .color = COLOUR, .depth = DEPTH, .depth_test = 1, \
    .compare = VK_COMPARE_OP_GREATER_OR_EQUAL, .layout = layout, __VA_ARGS__})
  pipe[D_SOLID] = DRAW(VG_SHADER(solid_vert), VG_SHADER(solid_frag), .depth_write = 1);
  pipe[D_GROUND] = DRAW(VG_SHADER(ground_vert), VG_SHADER(ground_frag), .depth_write = 1);
  pipe[D_CLOUD] = DRAW(VG_SHADER(cloud_vert), VG_SHADER(cloud_frag), .depth_write = 1);
  pipe[D_CLOUD_LOW] = DRAW(VG_SHADER(cloud_vert), VG_SHADER(cloud_frag), .depth_write = 1, .constants = &variant);
  pipe[D_FIRE] = DRAW(puff, VG_SHADER(fire_frag), .depth_write = 1);
  pipe[D_BALL] = DRAW(puff, VG_SHADER(ball_frag), .depth_write = 1, .constants = &variant);
  pipe[D_GAS] = DRAW(VG_SHADER(plume_vert), VG_SHADER(plume_frag), .depth_write = 1);
  pipe[D_MOON] = DRAW(sky, VG_SHADER(moon_frag), .depth_write = 1, .constants = &variant);
  pipe[D_SKY] = DRAW(sky, VG_SHADER(sky_frag), .depth_write = 0);
  pipe[D_INK] = DRAW(ink, ink_colour, .depth_write = 1, .blend = VG_PREMULTIPLIED);
  pipe[D_INK_EDGE] = DRAW(ink, ink_colour, .depth_write = 0, .blend = VG_PREMULTIPLIED, .constants = &variant);
  /* Ink on the ground, the shadows that fall over it, then all other ink. */
  pipe[D_SHADOW] = pipe[D_SOLID];
  pipe[D_INK2] = pipe[D_INK];
  pipe[D_INK2_EDGE] = pipe[D_INK_EDGE];
  pipe[D_SHEET] = vg_pipeline(&(VgPipeline){.vertex = VG_SHADER(sheet_vert), .fragment = VG_SHADER(sheet_frag), .color = COLOUR,
      .depth = DEPTH, .blend = VG_PREMULTIPLIED, .layout = layout});
}
void vg_commands(VkCommandBuffer c) {
  static const float far = 1e-7f; /* FAR in world.glsl */
  VkImage tables[] = {steps, dyes};
  for (unsigned i = 0; i < 2; i++)
    vg_image_barrier(c, tables[i], VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL,
        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_WRITE_BIT);
  vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_COMPUTE, layout, 0, 1, &set, 0, NULL);
  vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_COMPUTE, columns);
  vkCmdDispatch(c, VG_W / 240, 1, 1);
  VkMemoryBarrier written = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT, .dstAccessMask = VK_ACCESS_SHADER_READ_BIT};
  vkCmdPipelineBarrier(c, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 1, &written, 0, NULL, 0, NULL);

  vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 1, &set, 0, NULL);
  vkCmdBindIndexBuffer(c, vg.buffers[VG_INDEX], 0, VK_INDEX_TYPE_UINT16);
  vg_image_barrier(c, depth, VK_IMAGE_ASPECT_DEPTH_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
      VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT, 0, VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT, VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT);
  vg_begin(c, vg.target, depth_view, VG_W, VG_H, NULL, &far);
  VkPipeline bound = VK_NULL_HANDLE;
  for (unsigned d = 0; d < D_COUNT; d++) {
    if (pipe[d] && pipe[d] != bound) vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, bound = pipe[d]);
    vg_draw(c, d); /* the ground's four sample widths share one pipeline */
  }
  vg_end(c);
}
