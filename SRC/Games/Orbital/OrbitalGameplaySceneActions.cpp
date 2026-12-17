#include "stdafx.h"

#include "OrbitalGameplaySceneActions.h"

#include "Application/SceneActionManagement.h"
#include "ECSCore/ECSCorePropertyDrawer.h"
#include "ECSCore/EntityFactory.h"
#include "ECSCore/EntityTemplateManager.h"
#include "ECSCore/ModuleParameters.h"
#include "ECSGameplay_Common/ApparenceModule.h"
#include "OrbitalPathFollowerModule.h"
#include "PlanetarySOIManager.h"
#include "RenderingCore/DrawCommands.h"
#include "RenderingCore/GFXRepresentation.h"
#include "RenderingCore/GFXRepresentationDescriptor.h"
#include "RenderingCore/GFXRepresentationDescriptorManager.h"
#include "RenderingCore/MaterialManager.h"
#include "RenderingCore/MeshManager.h"

CEREAL_REGISTER_TYPE(ECSEngine::CreateSolarSystemSceneAction);
CEREAL_REGISTER_POLYMORPHIC_RELATION(ECSEngine::SceneActionWithBaseSceneItem, ECSEngine::CreateSolarSystemSceneAction)
CEREAL_REGISTER_TYPE(ECSEngine::CreatePlayerControlledRocketSceneAction);
CEREAL_REGISTER_POLYMORPHIC_RELATION(ECSEngine::SceneActionWithBaseSceneItem, ECSEngine::CreatePlayerControlledRocketSceneAction)
namespace ECSEngine
{

IMPLEMENT_SCENE_ACTION(CreateSolarSystemSceneAction);

CreateSolarSystemSceneAction::CreateSolarSystemSceneAction(const std::string& parName)
    : parent_type(parName)
{
}

void CreateSolarSystemSceneAction::VirtualInitialise(const SceneScenario* parScene)
{
    parent_type::VirtualInitialise(parScene);
    FSunTemplate = EntityTemplateManager::Instance().GetEntityTemplate(FSunTemplateName);
    FPlanetTemplate = EntityTemplateManager::Instance().GetEntityTemplate(FPlanetTemplateName);
    FMoonTemplate = EntityTemplateManager::Instance().GetEntityTemplate(FMoonTemplateName);
}

void CreateSolarSystemSceneAction::VirtualDrawEditor()
{
    parent_type::VirtualDrawEditor();

    if (ShouldShowEditor())
    {
        {
            const auto OldTemplate = FSunTemplateName;
            EDITOR_PROPERTY_ENTITY_TEMPLATE("Sun template", FSunTemplate, FSunTemplateName);
            if (FSunTemplateName != OldTemplate)
            {
                FSunTemplate = EntityTemplateManager::Instance().GetEntityTemplate(FSunTemplateName);
            }
        }
        {
            const auto OldTemplate = FPlanetTemplateName;
            EDITOR_PROPERTY_ENTITY_TEMPLATE("Planet template", FPlanetTemplate, FPlanetTemplateName);
            if (FPlanetTemplateName != OldTemplate)
            {
                FPlanetTemplate = EntityTemplateManager::Instance().GetEntityTemplate(FPlanetTemplateName);
            }
        }
        {
            const auto OldTemplate = FMoonTemplateName;
            EDITOR_PROPERTY_ENTITY_TEMPLATE("Moon template", FMoonTemplate, FMoonTemplateName);
            if (FMoonTemplateName != OldTemplate)
            {
                FMoonTemplate = EntityTemplateManager::Instance().GetEntityTemplate(FMoonTemplateName);
            }
        }
    }
}

bool CreateSolarSystemSceneAction::VirtualDrawInSceneEditor(Rendering::DrawCommandBuffer& parCommandBuffer, Rendering::MaterialInstanceHandle& parMaterial)
{
    parent_type::VirtualDrawInSceneEditor(parCommandBuffer, parMaterial);

    if (FPlanetTemplate == nullptr || FMoonTemplate == nullptr)
        return false;

    const bool hasApparenceModule = FPlanetTemplate->HasModule<ApparenceModule>() && FMoonTemplate->HasModule<ApparenceModule>();
    if (!hasApparenceModule)
        return false;

    const bool hasOrbitalPath = FMoonTemplate->HasModule<OrbitalPathFollowerModule>();
    if (!hasOrbitalPath)
        return false;

    const BaseSceneItem* item = GetSceneItem();
    if (item == nullptr)
        return false;

    DrawTemplate(FSunTemplate, vec3{ }, item, parCommandBuffer, parMaterial);

    const OrbitalPathFollowerModuleTemplate* const PlanetPathFollowerTemplate = (OrbitalPathFollowerModuleTemplate*)FPlanetTemplate->GetModuleTemplate<OrbitalPathFollowerModule>();
    AssertRelease(PlanetPathFollowerTemplate != nullptr);
    const vec3 PlanetPosition = PlanetPathFollowerTemplate->OrbitRadius() *
          vec3{ Cos(PlanetPathFollowerTemplate->OrbitPhase()), 0.f, Sin(PlanetPathFollowerTemplate->OrbitPhase()) };
    DrawTemplate(FPlanetTemplate, PlanetPosition, item, parCommandBuffer, parMaterial);

    const OrbitalPathFollowerModuleTemplate* const MoonPathFollowerTemplate = (OrbitalPathFollowerModuleTemplate*)FMoonTemplate->GetModuleTemplate<OrbitalPathFollowerModule>();
    AssertRelease(MoonPathFollowerTemplate != nullptr);

    const vec3 MoonPosition = PlanetPosition +
          MoonPathFollowerTemplate->OrbitRadius() * vec3{ Cos(MoonPathFollowerTemplate->OrbitPhase()), 0.f, Sin(MoonPathFollowerTemplate->OrbitPhase()) };
    DrawTemplate(FMoonTemplate, MoonPosition, item, parCommandBuffer, parMaterial);

    return true;
}

void CreateSolarSystemSceneAction::VirtualStart()
{
    parent_type::VirtualStart();

    AssertRelease(FSceneItem != nullptr);
    AssertRelease(FSunTemplate != nullptr);
    AssertRelease(FPlanetTemplate != nullptr);
    AssertRelease(FMoonTemplate != nullptr);

    ModuleParameters::ParameterContainer container;

    // Spawn the sun
    const vec3 SunPosition = FSceneItem->GetPosition();
    container.Set<ModuleParameters::Position>(FSceneItem->GetPosition());
    container.Set<ModuleParameters::EulerAnglesXYZ>(FSceneItem->GetEulerAngles());

    EntityId SunId = EntityFactory::RequestCreateEntity(FSunTemplate, container);
    PlanetarySOIManager::Instance().RegisterPlanet(SunId, EntityId());

    // Spawn the planet
    const OrbitalPathFollowerModuleTemplate* const PlanetPathFollowerTemplate = (OrbitalPathFollowerModuleTemplate*)FPlanetTemplate->GetModuleTemplate<OrbitalPathFollowerModule>();
    AssertRelease(PlanetPathFollowerTemplate != nullptr);
    const vec3 PlanetPosition = SunPosition +
          PlanetPathFollowerTemplate->OrbitRadius() * vec3{ Cos(PlanetPathFollowerTemplate->OrbitPhase()), 0.f, Sin(PlanetPathFollowerTemplate->OrbitPhase()) };

    container.Set<ModuleParameters::Position>(PlanetPosition);
    container.Set<ModuleParameters::OwnerId>(SunId);
    EntityId PlanetId = EntityFactory::RequestCreateEntity(FPlanetTemplate, container);
    PlanetarySOIManager::Instance().RegisterPlanet(PlanetId, SunId);

    // Spawn the moon
    const OrbitalPathFollowerModuleTemplate* const MoonPathFollowerTemplate = (OrbitalPathFollowerModuleTemplate*)FMoonTemplate->GetModuleTemplate<OrbitalPathFollowerModule>();
    AssertRelease(MoonPathFollowerTemplate != nullptr);

    container.Set<ModuleParameters::Position>(
          PlanetPosition + MoonPathFollowerTemplate->OrbitRadius() * vec3{ Cos(MoonPathFollowerTemplate->OrbitPhase()), 0.f, Sin(MoonPathFollowerTemplate->OrbitPhase()) });
    container.Set<ModuleParameters::OwnerId>(PlanetId);

    EntityId MoonId = EntityFactory::RequestCreateEntity(FMoonTemplate, container);
    PlanetarySOIManager::Instance().RegisterPlanet(MoonId, PlanetId);

    Finish();
}

void CreateSolarSystemSceneAction::DrawTemplate(const EntityTemplate* Template,
      const vec3 Offset,
      const BaseSceneItem* Item,
      Rendering::DrawCommandBuffer& parCommandBuffer,
      Rendering::MaterialInstanceHandle& parMaterial) const
{
    const ApparenceModuleTemplate* apparenceModuleTemplate = (ApparenceModuleTemplate*)Template->GetModuleTemplate<ApparenceModule>();
    AssertRelease(apparenceModuleTemplate != nullptr);
    const Rendering::GFXRepresentationDescriptor* descriptor = Rendering::GFXRepresentationDescriptorManager::Instance().Descriptor(
          apparenceModuleTemplate->GFXRepresentationDescriptorName());
    AssertRelease(descriptor != nullptr);

    const Rendering::MeshHandle meshHandle = Rendering::MeshManager::Instance().CreateMesh(descriptor->MeshFile());
    if (meshHandle.IsValid())
    {
        const vec3 eulerAngles = Item->GetEulerAngles();
        const mat4 mtx = Translation(Item->GetPosition() + Offset) * EulerAnglesXYZ(eulerAngles.x, eulerAngles.y, eulerAngles.z);

        if (descriptor->IsMultiPassMaterial())
        {
            const Rendering::MultiPassMaterialInstanceHandle instanceHandle = Rendering::MaterialManager::CreateMultiPassMaterialInstanceIFN(descriptor->MaterialName());
            parCommandBuffer.DrawMesh(meshHandle, instanceHandle, mtx);
        }
        else
        {
            const Rendering::MaterialInstanceHandle instanceHandle = Rendering::MaterialManager::CreateMaterialInstanceIFN(descriptor->MaterialName());
            parCommandBuffer.DrawMesh(meshHandle, (instanceHandle.IsValid()) ? instanceHandle : parMaterial, mtx);
        }
    }
}

IMPLEMENT_SCENE_ACTION(CreatePlayerControlledRocketSceneAction);

CreatePlayerControlledRocketSceneAction::CreatePlayerControlledRocketSceneAction(const std::string& parName)
    : parent_type(parName)
{
}

void CreatePlayerControlledRocketSceneAction::VirtualInitialise(const SceneScenario* parScene)
{
    parent_type::VirtualInitialise(parScene);
    FRocketTemplate = EntityTemplateManager::Instance().GetEntityTemplate(FRocketTemplateName);
    FPlayerTemplate = EntityTemplateManager::Instance().GetEntityTemplate(FPlayerTemplateName);
}

void CreatePlayerControlledRocketSceneAction::VirtualDrawEditor()
{
    parent_type::VirtualDrawEditor();

    if (ShouldShowEditor())
    {
        {
            const auto OldTemplate = FRocketTemplateName;
            EDITOR_PROPERTY_ENTITY_TEMPLATE("Rocket template", FRocketTemplate, FRocketTemplateName);
            if (FRocketTemplateName != OldTemplate)
            {
                FRocketTemplate = EntityTemplateManager::Instance().GetEntityTemplate(FRocketTemplateName);
            }
        }
        {
            const auto OldTemplate = FPlayerTemplateName;
            EDITOR_PROPERTY_ENTITY_TEMPLATE("Player template", FPlayerTemplate, FPlayerTemplateName);
            if (FPlayerTemplateName != OldTemplate)
            {
                FPlayerTemplate = EntityTemplateManager::Instance().GetEntityTemplate(FPlayerTemplateName);
            }
        }
    }
}

bool CreatePlayerControlledRocketSceneAction::VirtualDrawInSceneEditor(Rendering::DrawCommandBuffer& parCommandBuffer, Rendering::MaterialInstanceHandle& parMaterial)
{
    parent_type::VirtualDrawInSceneEditor(parCommandBuffer, parMaterial);

    if (FRocketTemplate == nullptr || !FRocketTemplate->HasModule<ApparenceModule>())
        return false;

    const BaseSceneItem* item = GetSceneItem();
    if (item == nullptr)
        return false;

    DrawTemplate(FRocketTemplate, vec3{ }, item, parCommandBuffer, parMaterial);
    return true;
}

void CreatePlayerControlledRocketSceneAction::VirtualStart()
{
    parent_type::VirtualStart();

    AssertRelease(FSceneItem != nullptr);
    AssertRelease(FRocketTemplate != nullptr);
    AssertRelease(FPlayerTemplate != nullptr);

    ModuleParameters::ParameterContainer container;
    container.Set<ModuleParameters::Position>(FSceneItem->GetPosition());
    container.Set<ModuleParameters::EulerAnglesXYZ>(FSceneItem->GetEulerAngles());

    const EntityId rocketId = EntityFactory::RequestCreateEntity(FRocketTemplate, container);

    container.Set<ModuleParameters::TargetId>(rocketId);
    EntityFactory::RequestCreateEntity(FPlayerTemplate, container);

    Finish();
}

void CreatePlayerControlledRocketSceneAction::DrawTemplate(const EntityTemplate* Template,
      const vec3 Offset,
      const BaseSceneItem* Item,
      Rendering::DrawCommandBuffer& parCommandBuffer,
      Rendering::MaterialInstanceHandle& parMaterial) const
{
    const ApparenceModuleTemplate* apparenceModuleTemplate = (ApparenceModuleTemplate*)Template->GetModuleTemplate<ApparenceModule>();
    AssertRelease(apparenceModuleTemplate != nullptr);
    const Rendering::GFXRepresentationDescriptor* descriptor = Rendering::GFXRepresentationDescriptorManager::Instance().Descriptor(
          apparenceModuleTemplate->GFXRepresentationDescriptorName());
    AssertRelease(descriptor != nullptr);

    const Rendering::MeshHandle meshHandle = Rendering::MeshManager::Instance().CreateMesh(descriptor->MeshFile());
    if (meshHandle.IsValid())
    {
        const vec3 eulerAngles = Item->GetEulerAngles();
        const mat4 mtx = Translation(Item->GetPosition() + Offset) * EulerAnglesXYZ(eulerAngles.x, eulerAngles.y, eulerAngles.z);

        if (descriptor->IsMultiPassMaterial())
        {
            const Rendering::MultiPassMaterialInstanceHandle instanceHandle = Rendering::MaterialManager::CreateMultiPassMaterialInstanceIFN(descriptor->MaterialName());
            parCommandBuffer.DrawMesh(meshHandle, instanceHandle, mtx);
        }
        else
        {
            const Rendering::MaterialInstanceHandle instanceHandle = Rendering::MaterialManager::CreateMaterialInstanceIFN(descriptor->MaterialName());
            parCommandBuffer.DrawMesh(meshHandle, (instanceHandle.IsValid()) ? instanceHandle : parMaterial, mtx);
        }
    }
}

} // namespace ECSEngine
