#include "renderer.h"
#include "raymath.h"

// GLSL 330 embutido para não depender de caminho externo ao executar o binário.
static constexpr const char* kToonVertexShader = R"(
#version 330

in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;

uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;

out vec3 fragPosition;
out vec3 fragNormal;
out vec4 fragColor;

void main() {
    vec4 worldPos = matModel * vec4(vertexPosition, 1.0);
    fragPosition = worldPos.xyz;
    fragNormal = normalize(vec3(matNormal * vec4(vertexNormal, 0.0)));
    fragColor = vertexColor;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)";

// Cel-shading discreto: 3 faixas com transição suave (smoothstep),
// luz ambiente azulada e rim light bem sutil para leitura espacial.
static constexpr const char* kToonFragmentShader = R"(
#version 330

in vec3 fragPosition;
in vec3 fragNormal;
in vec4 fragColor;

uniform vec4 colDiffuse;
uniform vec3 viewPos;
uniform vec3 lightDir;

out vec4 finalColor;

void main() {
    vec3 N = normalize(fragNormal);
    vec3 L = normalize(lightDir);
    vec3 V = normalize(viewPos - fragPosition);

    float ndl = dot(N, L) * 0.5 + 0.5; // Half-Lambert para sombras mais macias

    // Faixas discretas com transição suave (sem corte seco)
    float bandLow  = smoothstep(0.32, 0.44, ndl);
    float bandHigh = smoothstep(0.68, 0.80, ndl);
    float toon = mix(0.62, 0.84, bandLow);
    toon = mix(toon, 1.06, bandHigh);

    // Leve contraste entre sombra fria (céu) e luz quente (sol)
    vec3 coolShadow = vec3(0.88, 0.92, 1.00);
    vec3 warmLight  = vec3(1.03, 1.01, 0.96);
    vec3 lightTint  = mix(coolShadow, warmLight, bandLow);

    // Rim light discreto apenas nas bordas
    float rim = 1.0 - max(dot(N, V), 0.0);
    float rimFactor = smoothstep(0.68, 0.92, rim) * 0.14;

    vec3 baseColor = fragColor.rgb * colDiffuse.rgb;
    vec3 color = baseColor * toon * lightTint + vec3(rimFactor);

    finalColor = vec4(color, fragColor.a * colDiffuse.a);
}
)";

void Renderer::Init() {
    toonShader_ = LoadShaderFromMemory(kToonVertexShader, kToonFragmentShader);
    if (toonShader_.id > 0) {
        viewPosLoc_ = GetShaderLocation(toonShader_, "viewPos");
        lightDirLoc_ = GetShaderLocation(toonShader_, "lightDir");

        Vector3 lightDir = Vector3Normalize(Vector3{ 0.55f, 0.85f, 0.45f });
        float lightValues[3] = { lightDir.x, lightDir.y, lightDir.z };
        SetShaderValue(toonShader_, lightDirLoc_, lightValues, SHADER_UNIFORM_VEC3);
        shaderReady_ = true;
    }
}

void Renderer::Shutdown() {
    if (shaderReady_) {
        UnloadShader(toonShader_);
        shaderReady_ = false;
    }
}

void Renderer::DrawScene(const World& world, const Player& player, const MagicSystem& magic, const Camera3D& camera, bool drawPlayerModel) {
    if (shaderReady_) {
        float viewValues[3] = { camera.position.x, camera.position.y, camera.position.z };
        SetShaderValue(toonShader_, viewPosLoc_, viewValues, SHADER_UNIFORM_VEC3);
        BeginShaderMode(toonShader_);
    }

    for (const auto& block : world.blocks) {
        if (block.kind == BlockKind::Portal) {
            DrawCylinder(block.center, block.size.x * 0.5f, block.size.x * 0.5f, block.size.y, 24, block.color);
        } else {
            DrawCubeV(block.center, block.size, block.color);
        }
    }

    if (drawPlayerModel) {
        Color robeColor = (player.activeClass == ClassType::FireMage)
            ? Color{ 218, 92, 54, 255 }
            : Color{ 122, 74, 206, 255 };
        Vector3 bodyCenter = Vector3Add(player.position, Vector3{ 0.0f, 0.85f, 0.0f });
        DrawCapsule(
            Vector3Add(player.position, Vector3{ 0.0f, 0.35f, 0.0f }),
            Vector3Add(player.position, Vector3{ 0.0f, 1.35f, 0.0f }),
            Player::kRadius,
            10,
            6,
            robeColor
        );
        DrawSphere(Vector3Add(bodyCenter, Vector3{ 0.0f, 0.72f, 0.0f }), 0.28f, Color{ 245, 220, 195, 255 });
    }

    if (shaderReady_) {
        EndShaderMode();
    }

    // Pontes de luz temporárias (translúcidas)
    for (const auto& plat : magic.tempPlatforms) {
        float alpha = (plat.lifetime < 1.5f) ? (plat.lifetime / 1.5f) : 1.0f;
        Color c = plat.color;
        c.a = static_cast<unsigned char>(210.0f * alpha);
        DrawCubeV(plat.center, plat.size, c);
        DrawCubeWiresV(plat.center, plat.size, Color{ 255, 248, 200, static_cast<unsigned char>(240.0f * alpha) });
    }

    // Projéteis mágicos
    for (const auto& proj : magic.projectiles) {
        DrawSphere(proj.position, proj.radius, proj.color);
        Color core{ 255, 255, 255, 200 };
        DrawSphere(proj.position, proj.radius * 0.5f, core);
    }

    // Ondas de choque gravitacionais
    for (const auto& wave : magic.shockwaves) {
        float alpha = wave.lifetime / wave.maxLifetime;
        Color c = wave.color;
        c.a = static_cast<unsigned char>(220.0f * alpha);
        DrawCylinderWires(wave.center, wave.radius, wave.radius, 0.12f, 28, c);
    }

    // Partículas leves
    for (const auto& pt : magic.particles) {
        float t = pt.lifetime / pt.maxLifetime;
        Color c = pt.color;
        c.a = static_cast<unsigned char>(240.0f * t);
        DrawSphere(pt.position, pt.radius * t, c);
    }

    // Grade sutil no chão para referência espacial (fora do shader)
    DrawGrid(20, 2.0f);
}
