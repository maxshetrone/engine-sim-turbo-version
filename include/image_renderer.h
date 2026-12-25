#ifndef ATG_ENGINE_SIM_IMAGE_RENDERER_H
#define ATG_ENGINE_SIM_IMAGE_RENDERER_H

#include "delta.h"

#include <string>
#include <vector>

class EngineSimApplication;

// Draws textured quads (PNG thumbnails, v1.7.0) on top of the UI geometry.
// Reuses the console vertex layout and delta's ConsoleShaders state class
// with its own small shader (assets/shaders/image_shader.fx) that samples
// all four channels of the texture. The stage is created before the console
// text stage, so images sit above the UI shapes and below the text.
class ImageRenderer {
    public:
        ImageRenderer();
        ~ImageRenderer();

        void initialize(
            EngineSimApplication *app,
            dbasic::ShaderSet *shaderSet,
            ysRenderTarget *renderTarget,
            const std::string &shaderPath);
        void destroy();

        // Clears the queued quads (called at the start of every frame).
        void reset();

        // Queues a screen-space image quad. Coordinates are window pixels
        // with the origin at the top-left corner.
        void draw(
            ysTexture *texture,
            float x0, float y0, float x1, float y1,
            float alpha = 1.0f);

        // Issues the draw calls for everything queued this frame.
        void flush();

        bool isAvailable() const { return m_program != nullptr; }

    protected:
        struct Quad {
            ysTexture *texture;
            float x0, y0, x1, y1;
            float alpha;
        };

        EngineSimApplication *m_app;

        ysShader *m_vertexShader;
        ysShader *m_pixelShader;
        ysInputLayout *m_inputLayout;
        ysShaderProgram *m_program;

        dbasic::ConsoleShaders m_shaders;

        ysGPUBuffer *m_vertexBuffer;
        ysGPUBuffer *m_indexBuffer;
        dbasic::ConsoleVertex *m_vertexData;
        unsigned short *m_indexData;
        int m_capacity;   // quads

        std::vector<Quad> m_quads;
};

#endif /* ATG_ENGINE_SIM_IMAGE_RENDERER_H */
