#pragma once

namespace ECSEngine
{
struct ManeuverNode
{
    bool Active() const { return FbActive; }
    void SetActive(const bool Value) { FbActive = Value; }

    double TimeToNode() const { return FTimeToNode; }
    void SetTimeToNode(const double Value) { FTimeToNode = Value; }

    double TimeToBurn() const { return FTimeToBurn; }
    void SetTimeToBurn(const double Value) { FTimeToBurn = Value; }

    const vec3& BurnCommand() const { return FBurnCommand; }
    void SetBurnCommand(const vec3& Value) { FBurnCommand = Value; }

private:
    double FTimeToNode = 0.0;
    double FTimeToBurn = 0.0;
    vec3 FBurnCommand = vec3(0.f);
    bool FbActive = false;
};

} // namespace ECSEngine