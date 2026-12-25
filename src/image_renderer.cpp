#include "../include/image_renderer.h"

#include "../include/engine_sim_application.h"

ImageRenderer::ImageRenderer() {
    m_app = nullptr;
    m_vertexShader = nullptr;
    m_pixelShader = nullptr;
    m_inputLayout = nullptr;
    m_program = nullptr;
    m_vertexBuffer = nullptr;
    m_indexBuffer = nullptr;
    m_vertexData = nullptr;
    m_indexData = nullptr;
    m_capacity = 0;
}

ImageRenderer::~ImageRenderer() {
    /* void */
}

void ImageRenderer::initialize(
    EngineSimApplication *app,
    dbasic::ShaderSet *shaderSet,
    ysRenderTarget *renderTarget,
    const std::string &shaderPath)
{
    m_app = app;

    ysDevice *device = app->getEngine()->GetDevice();
    if (device == nullptr) return;

    if (device->CreateVertexShader(&m_vertexShader, shaderPath.c_str(), "VS_IMAGE")
        != ysError::None)
    {
        return;
    }

    if (device->CreatePixelShader(&m_pixelShader, shaderPath.c_str(), "PS_IMAGE")
        != ysError::None)
    {
        return;
    }

    // Same layout as delta's console vertex (positions, uv, color).
    ysRenderGeometryFormat format;
    format.AddChannel("POSITION", 0,
        ysRenderGeometryChannel::ChannelFormat::R32G32_FLOAT);
    format.AddChannel("TEXCOORD", sizeof(float) * 2,
        ysRenderGeometryChannel::ChannelFormat::R32G32_FLOAT);
    format.AddChannel("COLOR", sizeof(float) * (2 + 2),
        ysRenderGeometryChannel::ChannelFormat::R32G32B32A32_FLOAT);

    if (device->CreateInputLayout(&m_inputLayout, m_vertexShader, &format)
        != ysError::None)
    {
        return;
    }

    if (device->CreateShaderProgram(&m_program) != ysError::None) return;
    device->AttachShader(m_program, m_vertexShader);
    device->AttachShader(m_program, m_pixelShader);
    if (device->LinkProgram(m_program) != ysError::None) return;

    if (m_shaders.Initialize(shaderSet, renderTarget, m_program, m_inputLayout)
        != ysError::None)
    {
        return;
    }

    m_capacity = 128;
    m_vertexData = new dbasic::ConsoleVertex[m_capacity * 4];
    m_indexData = new unsigned short[m_capacity * 6];

    for (int i = 0; i < m_capacity; ++i) {
        m_indexData[i * 6 + 0] = (unsigned short)(i * 4 + 2);
        m_indexData[i * 6 + 1] = (unsigned short)(i * 4 + 1);
        m_indexData[i * 6 + 2] = (unsigned short)(i * 4 + 0);

        m_indexData[i * 6 + 3] = (unsigned short)(i * 4 + 3);
        m_indexData[i * 6 + 4] = (unsigned short)(i * 4 + 2);
        m_indexData[i * 6 + 5] = (unsigned short)(i * 4 + 0);
    }

    device->CreateVertexBuffer(
        &m_vertexBuffer,
        sizeof(dbasic::ConsoleVertex) * m_capacity * 4,
        (char *)m_vertexData);
    device->CreateIndexBuffer(
        &m_indexBuffer,
        sizeof(unsigned short) * m_capacity * 6,
        (char *)m_indexData);
}

void ImageRenderer::destroy() {
    if (m_app == nullptr) return;

    ysDevice *device = m_app->getEngine()->GetDevice();
    if (device != nullptr) {
        if (m_vertexBuffer != nullptr) device->DestroyGPUBuffer(m_vertexBuffer);
        if (m_indexBuffer != nullptr) device->DestroyGPUBuffer(m_indexBuffer);
        if (m_program != nullptr) device->DestroyShaderProgram(m_program);
        if (m_inputLayout != nullptr) device->DestroyInputLayout(m_inputLayout);
        if (m_vertexShader != nullptr) device->DestroyShader(m_vertexShader);
        if (m_pixelShader != nullptr) device->DestroyShader(m_pixelShader);
    }

    delete[] m_vertexData;
    delete[] m_indexData;
    m_vertexData = nullptr;
    m_indexData = nullptr;
    m_vertexBuffer = nullptr;
    m_indexBuffer = nullptr;
    m_program = nullptr;
    m_inputLayout = nullptr;
    m_vertexShader = nullptr;
    m_pixelShader = nullptr;
    m_capacity = 0;
    m_app = nullptr;
}

void ImageRenderer::reset() {
    m_quads.clear();
}

void ImageRenderer::draw(
    ysTexture *texture,
    float x0, float y0, float x1, float y1,
    float alpha)
{
    if (texture == nullptr || m_program == nullptr) return;
    if ((int)m_quads.size() >= m_capacity) return;

    m_quads.push_back({ texture, x0, y0, x1, y1, alpha });
}

void ImageRenderer::flush() {
    if (m_quads.empty() || m_program == nullptr || m_app == nullptr) {
        m_quads.clear();
        return;
    }

    dbasic::DeltaEngine *engine = m_app->getEngine();
    ysDevice *device = engine->GetDevice();

    const float screenWidth = (float)engine->GetScreenWidth();
    const float screenHeight = (float)engine->GetScreenHeight();
    const float halfW = screenWidth * 0.5f;
    const float halfH = screenHeight * 0.5f;

    const int count = (int)m_quads.size();
    for (int i = 0; i < count; ++i) {
        const Quad &q = m_quads[i];
        dbasic::ConsoleVertex *v = m_vertexData + i * 4;

        const float px0 = q.x0 - halfW;
        const float px1 = q.x1 - halfW;
        const float pyTop = halfH - q.y0;
        const float pyBot = halfH - q.y1;

        v[0].Pos = ysVector2(px0, pyTop);
        v[1].Pos = ysVector2(px1, pyTop);
        v[2].Pos = ysVector2(px1, pyBot);
        v[3].Pos = ysVector2(px0, pyBot);

        v[0].TexCoord = ysVector2(0.0f, 0.0f);
        v[1].TexCoord = ysVector2(1.0f, 0.0f);
        v[2].TexCoord = ysVector2(1.0f, 1.0f);
        v[3].TexCoord = ysVector2(0.0f, 1.0f);

        const ysVector4 color = ysVector4(1.0f, 1.0f, 1.0f, q.alpha);
        v[0].Color = color;
        v[1].Color = color;
        v[2].Color = color;
        v[3].Color = color;
    }

    device->EditBufferDataRange(
        m_vertexBuffer,
        (char *)m_vertexData,
        sizeof(dbasic::ConsoleVertex) * count * 4,
        0);

    m_shaders.SetScreenDimensions(screenWidth, screenHeight);
    m_shaders.CalculateCamera();

    for (int i = 0; i < count; ++i) {
        m_shaders.SetTexture(m_quads[i].texture);
        engine->DrawGeneric(
            m_shaders.GetFlags(),
            m_indexBuffer,
            m_vertexBuffer,
            sizeof(dbasic::ConsoleVertex),
            i * 6,
            i * 4,
            2,
            false,
            0);
    }

    m_quads.clear();
}

