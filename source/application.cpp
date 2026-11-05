#include "application.hpp"

#include <array>
#include <fstream>
#include <vector>
#include <iostream>

#include <imgui.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

namespace application {

// ====================== Данные ======================
struct Vertex {
    glm::vec3 pos;
    glm::vec3 color;
};

static const std::array<Vertex, 8> vertices = {{
    {{-1.0f, -0.5f, -0.4f}, {0.9f, 0.2f, 0.2f}}, // 0
    {{ 1.0f, -0.5f, -0.4f}, {0.2f, 0.9f, 0.2f}}, // 1
    {{ 1.0f,  0.5f, -0.4f}, {0.2f, 0.2f, 0.9f}}, // 2
    {{-1.0f,  0.5f, -0.4f}, {0.9f, 0.9f, 0.2f}}, // 3
    {{-1.0f, -0.5f,  0.4f}, {0.9f, 0.2f, 0.9f}}, // 4
    {{ 1.0f, -0.5f,  0.4f}, {0.2f, 0.9f, 0.9f}}, // 5
    {{ 1.0f,  0.5f,  0.4f}, {1.0f, 1.0f, 1.0f}}, // 6
    {{-1.0f,  0.5f,  0.4f}, {0.6f, 0.6f, 0.6f}}, // 7
}};

// 12 рёбер параллелепипеда (LINE_LIST)
static const std::array<uint16_t, 24> edge_indices = {{
    0,1, 1,2, 2,3, 3,0,   // задняя грань
    4,5, 5,6, 6,7, 7,4,   // передняя грань
    0,4, 1,5, 2,6, 3,7    // соединяющие рёбра
}};
static VkBuffer      edge_index_buffer = VK_NULL_HANDLE;
static VmaAllocation edge_index_alloc  = VK_NULL_HANDLE;

static VkPipeline pipeline_wire = VK_NULL_HANDLE;

static const std::array<uint16_t, 36> indices = {{
    0, 1, 2,  2, 3, 0,
    4, 5, 6,  6, 7, 4,
    0, 4, 7,  7, 3, 0,
    1, 5, 6,  6, 2, 1,
    3, 2, 6,  6, 7, 3,
    0, 1, 5,  5, 4, 0
}};

// ====================== Состояние ======================
static float rotation_x = 30.0f;
static float rotation_y = 45.0f;
static float rotation_z = 0.0f;
static float scale     = 1.0f;
static float translate_x = 0.0f;
static float translate_y = 0.0f;
static float translate_z = -3.0f;

static bool  use_perspective = true;
static float fov             = 45.0f;
static float ortho_size      = 2.0f;

// ====================== Vulkan ресурсы ======================
static VkBuffer       vertex_buffer = VK_NULL_HANDLE;
static VmaAllocation  vertex_alloc  = VK_NULL_HANDLE;
static VkBuffer       index_buffer  = VK_NULL_HANDLE;
static VmaAllocation  index_alloc   = VK_NULL_HANDLE;

static VkShaderModule vert_module = VK_NULL_HANDLE;
static VkShaderModule frag_module = VK_NULL_HANDLE;
static VkPipelineLayout pipeline_layout = VK_NULL_HANDLE;
static VkPipeline       pipeline        = VK_NULL_HANDLE;

// ====================== Вспомогательные функции ======================
static std::vector<char> readFile(const std::string& filename) {
    std::ifstream file(filename, std::ios::ate | std::ios::binary);
    if (!file.is_open()) {
        throw std::runtime_error("failed to open file: " + filename);
    }
    size_t size = file.tellg();
    std::vector<char> buffer(size);
    file.seekg(0);
    file.read(buffer.data(), size);
    return buffer;
}

static VkShaderModule createShaderModule(const std::vector<char>& code) {
    VkShaderModuleCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    info.codeSize = code.size();
    info.pCode = reinterpret_cast<const uint32_t*>(code.data());

    VkShaderModule module;
    if (vkCreateShaderModule(graphics::internal::context.device, &info, nullptr, &module) != VK_SUCCESS) {
        throw std::runtime_error("failed to create shader module");
    }
    return module;
}

static void createBuffers() {
    auto& ctx = graphics::internal::context;

    // Vertex buffer
    {
        VkBufferCreateInfo bufInfo{};
        bufInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        bufInfo.size = sizeof(vertices);
        bufInfo.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;

        VmaAllocationCreateInfo allocInfo{};
        allocInfo.usage = VMA_MEMORY_USAGE_CPU_TO_GPU;

        vmaCreateBuffer(ctx.allocator, &bufInfo, &allocInfo, &vertex_buffer, &vertex_alloc, nullptr);

        void* data;
        vmaMapMemory(ctx.allocator, vertex_alloc, &data);
        memcpy(data, vertices.data(), sizeof(vertices));
        vmaUnmapMemory(ctx.allocator, vertex_alloc);
    }

    // Index buffer
    {
        VkBufferCreateInfo bufInfo{};
        bufInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        bufInfo.size = sizeof(indices);
        bufInfo.usage = VK_BUFFER_USAGE_INDEX_BUFFER_BIT;

        VmaAllocationCreateInfo allocInfo{};
        allocInfo.usage = VMA_MEMORY_USAGE_CPU_TO_GPU;

        vmaCreateBuffer(ctx.allocator, &bufInfo, &allocInfo, &index_buffer, &index_alloc, nullptr);

        void* data;
        vmaMapMemory(ctx.allocator, index_alloc, &data);
        memcpy(data, indices.data(), sizeof(indices));
        vmaUnmapMemory(ctx.allocator, index_alloc);
    }
	
    {
        VkBufferCreateInfo bufInfo{};
        bufInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        bufInfo.size = sizeof(edge_indices);
        bufInfo.usage = VK_BUFFER_USAGE_INDEX_BUFFER_BIT;

        VmaAllocationCreateInfo allocInfo{};
        allocInfo.usage = VMA_MEMORY_USAGE_CPU_TO_GPU;

        vmaCreateBuffer(ctx.allocator, &bufInfo, &allocInfo,
                        &edge_index_buffer, &edge_index_alloc, nullptr);

        void* data;
        vmaMapMemory(ctx.allocator, edge_index_alloc, &data);
        memcpy(data, edge_indices.data(), sizeof(edge_indices));
        vmaUnmapMemory(ctx.allocator, edge_index_alloc);
    }
}

static void createPipeline() {
    auto& ctx = graphics::internal::context;

    auto vertCode = readFile("shaders/cube.vert.spv");
    auto fragCode = readFile("shaders/cube.frag.spv");
    vert_module = createShaderModule(vertCode);
    frag_module = createShaderModule(fragCode);

    VkPipelineShaderStageCreateInfo stages[2]{};
    stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = vert_module;
    stages[0].pName = "main";

    stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = frag_module;
    stages[1].pName = "main";

    // Vertex input
    VkVertexInputBindingDescription binding{};
    binding.binding = 0;
    binding.stride = sizeof(Vertex);
    binding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;

    VkVertexInputAttributeDescription attrs[2]{};
    attrs[0].location = 0;
    attrs[0].binding = 0;
    attrs[0].format = VK_FORMAT_R32G32B32_SFLOAT;
    attrs[0].offset = offsetof(Vertex, pos);

    attrs[1].location = 1;
    attrs[1].binding = 0;
    attrs[1].format = VK_FORMAT_R32G32B32_SFLOAT;
    attrs[1].offset = offsetof(Vertex, color);

    VkPipelineVertexInputStateCreateInfo vertexInput{};
    vertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    vertexInput.vertexBindingDescriptionCount = 1;
    vertexInput.pVertexBindingDescriptions = &binding;
    vertexInput.vertexAttributeDescriptionCount = 2;
    vertexInput.pVertexAttributeDescriptions = attrs;

    VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
    inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    VkPipelineViewportStateCreateInfo viewportState{};
    viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewportState.viewportCount = 1;
    viewportState.scissorCount = 1;

    VkPipelineRasterizationStateCreateInfo rasterizer{};
    rasterizer.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
    rasterizer.cullMode = VK_CULL_MODE_NONE;
    rasterizer.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rasterizer.lineWidth = 1.0f;

    VkPipelineMultisampleStateCreateInfo multisampling{};
    multisampling.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineDepthStencilStateCreateInfo depthStencil{};
    depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    depthStencil.depthTestEnable = VK_TRUE;
    depthStencil.depthWriteEnable = VK_TRUE;
    depthStencil.depthCompareOp = VK_COMPARE_OP_LESS;

    VkPipelineColorBlendAttachmentState colorBlendAttachment{};
    colorBlendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                          VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

    VkPipelineColorBlendStateCreateInfo colorBlending{};
    colorBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    colorBlending.attachmentCount = 1;
    colorBlending.pAttachments = &colorBlendAttachment;

    VkDynamicState dynamicStates[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynamicState{};
    dynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamicState.dynamicStateCount = 2;
    dynamicState.pDynamicStates = dynamicStates;

    // Push constants
    VkPushConstantRange pushRange{};
	pushRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
	pushRange.offset = 0;
	pushRange.size = sizeof(glm::mat4) + sizeof(glm::vec4);  // mvp + forceColor

    VkPipelineLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    layoutInfo.pushConstantRangeCount = 1;
    layoutInfo.pPushConstantRanges = &pushRange;

    vkCreatePipelineLayout(ctx.device, &layoutInfo, nullptr, &pipeline_layout);

    VkGraphicsPipelineCreateInfo pipelineInfo{};
    pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pipelineInfo.stageCount = 2;
    pipelineInfo.pStages = stages;
    pipelineInfo.pVertexInputState = &vertexInput;
    pipelineInfo.pInputAssemblyState = &inputAssembly;
    pipelineInfo.pViewportState = &viewportState;
    pipelineInfo.pRasterizationState = &rasterizer;
    pipelineInfo.pMultisampleState = &multisampling;
    pipelineInfo.pDepthStencilState = &depthStencil;
    pipelineInfo.pColorBlendState = &colorBlending;
    pipelineInfo.pDynamicState = &dynamicState;
    pipelineInfo.layout = pipeline_layout;
    pipelineInfo.renderPass = ctx.render_pass;
    pipelineInfo.subpass = 0;

    vkCreateGraphicsPipelines(ctx.device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &pipeline);

    rasterizer.polygonMode = VK_POLYGON_MODE_LINE;
    rasterizer.lineWidth = 1.0f;   // толщина линий

    pipelineInfo.pRasterizationState = &rasterizer;
    vkCreateGraphicsPipelines(ctx.device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &pipeline_wire);
	
    inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_LINE_LIST;
    rasterizer.polygonMode = VK_POLYGON_MODE_FILL; // для линий не важно
    rasterizer.lineWidth = 1.0f;

    pipelineInfo.pInputAssemblyState = &inputAssembly;
    pipelineInfo.pRasterizationState = &rasterizer;

    vkCreateGraphicsPipelines(ctx.device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &pipeline_wire);
}

// ====================== Основные функции ======================
bool initialize() {
    try {
        createBuffers();
        createPipeline();
    } catch (const std::exception& e) {
        std::cerr << "Failed to initialize application: " << e.what() << std::endl;
        return false;
    }
    return true;
}

void shutdown() {
    auto& ctx = graphics::internal::context;
    vkQueueWaitIdle(ctx.graphics_queue);

    if (pipeline) vkDestroyPipeline(ctx.device, pipeline, nullptr);
    if (pipeline_layout) vkDestroyPipelineLayout(ctx.device, pipeline_layout, nullptr);
    if (vert_module) vkDestroyShaderModule(ctx.device, vert_module, nullptr);
    if (frag_module) vkDestroyShaderModule(ctx.device, frag_module, nullptr);

    if (vertex_buffer) vmaDestroyBuffer(ctx.allocator, vertex_buffer, vertex_alloc);
    if (index_buffer)  vmaDestroyBuffer(ctx.allocator, index_buffer, index_alloc);
	if (pipeline_wire) vkDestroyPipeline(ctx.device, pipeline_wire, nullptr);
	if (edge_index_buffer) vmaDestroyBuffer(ctx.allocator, edge_index_buffer, edge_index_alloc);
}

void update([[maybe_unused]] double time) {
    ImGui::Begin("Lab 1 - Parallelepiped");

    ImGui::Text("Transformations");
    ImGui::SliderFloat("Rotation X", &rotation_x, -180.0f, 180.0f);
    ImGui::SliderFloat("Rotation Y", &rotation_y, -180.0f, 180.0f);
    ImGui::SliderFloat("Rotation Z", &rotation_z, -180.0f, 180.0f);
    ImGui::SliderFloat("Scale", &scale, 0.1f, 3.0f);
    ImGui::SliderFloat("Translate X", &translate_x, -5.0f, 5.0f);
    ImGui::SliderFloat("Translate Y", &translate_y, -5.0f, 5.0f);
    ImGui::SliderFloat("Translate Z", &translate_z, -10.0f, 0.0f);

    ImGui::Separator();
    ImGui::Text("Projection");
    ImGui::Checkbox("Perspective", &use_perspective);
    if (use_perspective) {
        ImGui::SliderFloat("FOV", &fov, 10.0f, 120.0f);
    } else {
        ImGui::SliderFloat("Ortho size", &ortho_size, 0.5f, 10.0f);
    }

    ImGui::End();
}

void render(const graphics::internal::FrameData& fd) {
    auto& ctx = graphics::internal::context;

    const VkCommandBufferBeginInfo begin_info = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
    };
    vkBeginCommandBuffer(fd.command_buffer, &begin_info);

    VkClearValue clear_values[2];
    clear_values[0].color = {{0.1f, 0.1f, 0.15f, 1.0f}};
    clear_values[1].depthStencil = {1.0f, 0};

    const VkRenderPassBeginInfo rp_info = {
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
        .renderPass = ctx.render_pass,
        .framebuffer = fd.framebuffer,
        .renderArea = {{0, 0}, ctx.swapchain_extent},
        .clearValueCount = 2,
        .pClearValues = clear_values,
    };

    vkCmdBeginRenderPass(fd.command_buffer, &rp_info, VK_SUBPASS_CONTENTS_INLINE);

    // Viewport & Scissor
    VkViewport viewport{};
    viewport.x = 0.0f;
    viewport.y = 0.0f;
    viewport.width = static_cast<float>(ctx.swapchain_extent.width);
    viewport.height = static_cast<float>(ctx.swapchain_extent.height);
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;
    vkCmdSetViewport(fd.command_buffer, 0, 1, &viewport);

    VkRect2D scissor{};
    scissor.offset = {0, 0};
    scissor.extent = ctx.swapchain_extent;
    vkCmdSetScissor(fd.command_buffer, 0, 1, &scissor);

    // Буферы
    VkBuffer vertexBuffers[] = {vertex_buffer};
    VkDeviceSize offsets[] = {0};
    vkCmdBindVertexBuffers(fd.command_buffer, 0, 1, vertexBuffers, offsets);
    vkCmdBindIndexBuffer(fd.command_buffer, index_buffer, 0, VK_INDEX_TYPE_UINT16);

    // Матрицы
    float aspect = static_cast<float>(ctx.swapchain_extent.width) /
                   static_cast<float>(ctx.swapchain_extent.height);

    glm::mat4 proj;
    if (use_perspective) {
        proj = glm::perspective(glm::radians(fov), aspect, 0.1f, 100.0f);
    } else {
        float size = ortho_size;
        proj = glm::ortho(-size * aspect, size * aspect, -size, size, 0.1f, 100.0f);
    }
    proj[1][1] *= -1.0f;

    glm::mat4 view = glm::lookAt(glm::vec3(0.0f, 0.0f, 0.0f),
                                 glm::vec3(0.0f, 0.0f, -1.0f),
                                 glm::vec3(0.0f, 1.0f, 0.0f));

    glm::mat4 model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(translate_x, translate_y, translate_z));
    model = glm::rotate(model, glm::radians(rotation_x), glm::vec3(1, 0, 0));
    model = glm::rotate(model, glm::radians(rotation_y), glm::vec3(0, 1, 0));
    model = glm::rotate(model, glm::radians(rotation_z), glm::vec3(0, 0, 1));
    model = glm::scale(model, glm::vec3(scale));

    // Структура push-constant
    struct PushData {
        glm::mat4 mvp;
        glm::vec4 forceColor;
    } push;

    // ===== 1. Заливка (цвета вершин) =====
    push.mvp = proj * view * model;
    push.forceColor = glm::vec4(0.0f);   // a = 0 → берём цвет вершины

    vkCmdPushConstants(fd.command_buffer, pipeline_layout,
                       VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
                       0, sizeof(PushData), &push);

    vkCmdBindPipeline(fd.command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    vkCmdBindIndexBuffer(fd.command_buffer, index_buffer, 0, VK_INDEX_TYPE_UINT16);
    vkCmdDrawIndexed(fd.command_buffer, static_cast<uint32_t>(indices.size()), 1, 0, 0, 0);

    // ===== 2. Чёрные рёбра =====
    if (pipeline_wire != VK_NULL_HANDLE) {
        glm::mat4 edge_model = glm::scale(model, glm::vec3(1.008f));
        push.mvp = proj * view * edge_model;
        push.forceColor = glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);  // чёрный

        vkCmdPushConstants(fd.command_buffer, pipeline_layout,
                           VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
                           0, sizeof(PushData), &push);

        vkCmdBindPipeline(fd.command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline_wire);
        vkCmdBindIndexBuffer(fd.command_buffer, edge_index_buffer, 0, VK_INDEX_TYPE_UINT16);
        vkCmdDrawIndexed(fd.command_buffer, static_cast<uint32_t>(edge_indices.size()), 1, 0, 0, 0);
    }

	vkCmdEndRenderPass(fd.command_buffer);
    vkEndCommandBuffer(fd.command_buffer);
}

} // namespace application