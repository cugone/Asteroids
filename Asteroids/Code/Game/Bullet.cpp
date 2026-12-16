#include "Game/Bullet.hpp"

#include "Engine/Audio/AudioSystem.hpp"

#include "Engine/Core/EngineCommon.hpp"

#include "Engine/Game/GameBase.hpp"

#include "Game/Asteroid.hpp"

#include "Engine/Renderer/Renderer.hpp"
#include "Engine/Renderer/Material.hpp"

#include "Engine/Scene/Components.hpp"

#include "Game/GameConfig.hpp"
#include "Game/Game.hpp"

Bullet::Bullet(std::weak_ptr<Scene> scene, const GameEntity* parent, Vector2 position, Vector2 velocity) noexcept
: GameEntity(scene.lock()->CreateEntity(), scene, parent)
{
    UpdateComponent<TransformComponent>(Matrix4::CreateTranslationMatrix(position));

    faction = m_gameParent->faction;
    SetPosition(position);
    SetVelocity(velocity);
    SetCosmeticRadius(15.0f);
    SetPhysicalRadius(10.0f);
    SetOrientationDegrees(velocity.CalcHeadingDegrees());
    ttl.SetSeconds(TimeUtils::FPSeconds{CalculateTtlFromDifficulty()});

    m_OnCreateSubscription = m_OnCreateEvent.subscribe(this, &Bullet::OnCreate);
    m_OnDestroySubscription = m_OnDestroyEvent.subscribe(this, &Bullet::OnDestroy);
    m_OnFireSubscription = m_OnFireEvent.subscribe(this, &Bullet::OnFire);
    m_OnCollisionSubscription = m_OnCollisionEvent.subscribe(this, &Bullet::OnCollision);
    m_OnHealthChangedSubscription = m_OnHealthChangedEvent.subscribe(this, &Bullet::AdjustHealth);

}

float Bullet::CalculateTtlFromDifficulty() const noexcept {
    if(auto* game = GetGameAs<Game>(); game != nullptr) {
        switch(game->gameOptions.GetDifficulty()) {
        case Difficulty::Easy: return 3.0f;
        case Difficulty::Normal: return 2.0f;
        case Difficulty::Hard: return 1.0f;
        default: return 0.0f;
        }
    }
    return 0.0f;
}

void Bullet::Update(TimeUtils::FPSeconds deltaSeconds) noexcept {
    GameEntity::Update(deltaSeconds);
    if(ttl.CheckAndReset()) {
        Kill();
        return;
    }

    const auto pos = GetPosition();
    const auto uvs = AABB2::Zero_to_One;
    const auto mat = GetMaterial();
    const auto tex = mat->GetTexture(Material::TextureID::Diffuse);
    const auto frameWidth = static_cast<float>(tex->GetDimensions().x);
    const auto frameHeight = static_cast<float>(tex->GetDimensions().y);
    const auto half_extents = Vector2{frameWidth, frameHeight} *0.5f;
    {
        const auto S = Matrix4::CreateScaleMatrix(half_extents);
        const auto R = Matrix4::Create2DRotationDegreesMatrix(GetOrientationDegrees());
        const auto T = Matrix4::CreateTranslationMatrix(GetPosition());
        UpdateComponent<TransformComponent>(Matrix4::MakeSRT(S, R, T));
    }

    auto& builder = m_mesh_builder;
    builder.Begin(PrimitiveType::Triangles);
    builder.SetColor(Rgba::White);

    builder.SetUV(Vector2{uvs.maxs.x, uvs.maxs.y});
    builder.AddVertex(Vector2{+0.5f, +0.5f});

    builder.SetUV(Vector2{uvs.mins.x, uvs.maxs.y});
    builder.AddVertex(Vector2{-0.5f, +0.5f});

    builder.SetUV(Vector2{uvs.mins.x, uvs.mins.y});
    builder.AddVertex(Vector2{-0.5f, -0.5f});

    builder.SetUV(Vector2{uvs.maxs.x, uvs.mins.y});
    builder.AddVertex(Vector2{+0.5f, -0.5f});

    builder.AddIndicies(Mesh::Builder::Primitive::Quad);
    builder.End(mat);

}

void Bullet::EndFrame() noexcept {
    GameEntity::EndFrame();
}

void Bullet::OnDestroy() noexcept {
    GameEntity::OnDestroy();
}

void Bullet::AdjustHealth([[maybe_unused]] int oldHealth, [[maybe_unused]] int newHealth) noexcept {
    if(const auto delta = newHealth - oldHealth; delta <= 0) {
        if(newHealth <= 0) {
            Kill();
        }
    }
}

Material* Bullet::GetMaterial() const noexcept {
    return g_theRenderer->GetMaterial("bullet");
}

void Bullet::OnFire() noexcept {
    /* DO NOTHING */
}

void Bullet::OnCollision([[maybe_unused]] GameEntity* a, [[maybe_unused]] GameEntity* b) noexcept {
    if(a->faction == b->faction) {
        return;
    }
    switch(b->faction) {
        case GameEntity::Faction::Enemy:
        {
            if(auto* game = GetGameAs<Game>(); game != nullptr) {
                if(auto* asUfo = dynamic_cast<Ufo*>(b); asUfo != nullptr) {
                    a->DecrementHealth();
                }
            }
        }
        break;
        case GameEntity::Faction::Asteroid:
        {
            if(auto* game = GetGameAs<Game>(); game != nullptr) {
                if(auto* asAsteroid = dynamic_cast<Asteroid*>(b); asAsteroid != nullptr) {
                    a->DecrementHealth();
                }
            }
        }
        break;
        default: break;
    }
}

void Bullet::OnCreate() noexcept {
    AudioSystem::SoundDesc desc{};
    desc.groupName = g_audiogroup_sound;
    g_theAudioSystem->Play(g_sound_shootpath, desc);
}

