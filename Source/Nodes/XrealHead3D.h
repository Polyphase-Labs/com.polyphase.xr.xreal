#pragma once

#include "Nodes/3D/Node3d.h"

#include <vector>

// A node that turns the way the wearer's head turns. Put a Camera3D under it (and make that
// camera the active one) to look around a scene by moving your head.
//
// Only this node's own rotation is driven, so its parent decides where the head is and which
// way "straight ahead" faces: parent it to a player body, a vehicle seat, or leave it at the
// scene root.
class XrealHead3D : public Node3D
{
public:
    DECLARE_NODE(XrealHead3D, Node3D);

    XrealHead3D();
    virtual ~XrealHead3D();

    virtual const char* GetTypeName() const override;
    virtual void GatherProperties(std::vector<Property>& outProps) override;

    virtual void Start() override;
    virtual void Stop() override;
    virtual void Tick(float deltaTime) override;
    virtual void EditorTick(float deltaTime) override;

    // Makes the direction the head points now "straight ahead".
    void Recenter();
    bool IsTracking() const;

    static bool HandlePropChange(Datum* datum, uint32_t index, const void* newValue);

protected:
    void ApplyAxisFlips();
    void ApplyStereo();
    void UpdateGlassesMode();
    void ApplyHeadRotation(float deltaTime);

    bool mAutoConnect = true;       // start looking for the glasses when the scene starts
    bool mRecenterOnStart = true;
    bool mTrackYaw = true;
    bool mTrackPitch = true;
    bool mTrackRoll = true;
    float mSmoothing = 0.0f;        // seconds; 0 follows the head exactly
    bool mPreviewInEditor = false;  // follow the glasses while editing, not just while playing
    bool mFlipPitch = false;        // for glasses whose sensor is mounted the other way round
    bool mFlipYaw = false;
    bool mFlipRoll = false;

    bool mStereo = false;           // draw side by side for the glasses' 3D mode
    bool mHalfSbs = true;           // the glasses' Half SBS mode; off is Full SBS
    bool mSwitchGlasses = false;    // ask the glasses for Full SBS when stereo starts
    float mEyeSeparation = 0.064f;  // world units between the eyes
    float mConvergence = 3.0f;      // world units to the depth of the virtual screen

    bool mHasApplied = false;
    bool mSwitchPending = false;    // waiting for the glasses to connect before asking
    bool mSwitchedGlasses = false;  // the glasses were put into 3D by this node
};
