#include "Nodes/XrealHead3D.h"

#include "Tracking/XrealLink.h"
#include "Stereo/XrealStereo.h"
#include "Control/XrealControl.h"

#include "Engine.h"
#include "Log.h"
#include "Datum.h"

#include <cmath>

FORCE_LINK_DEF(XrealHead3D);
DEFINE_NODE(XrealHead3D, Node3D);

XrealHead3D::XrealHead3D()
{
}

XrealHead3D::~XrealHead3D()
{
}

const char* XrealHead3D::GetTypeName() const
{
    return "XrealHead3D";
}

bool XrealHead3D::HandlePropChange(Datum* datum, uint32_t /*index*/, const void* newValue)
{
    Property* prop = static_cast<Property*>(datum);
    XrealHead3D* node = static_cast<XrealHead3D*>(prop->mOwner);
    if (node == nullptr || newValue == nullptr)
    {
        return false;
    }

    // This runs before the engine stores the new value, so each branch stores it itself and
    // returns true to say it has been handled.
    if (prop->mName == "Stereo 3D")
    {
        node->mStereo = *static_cast<const bool*>(newValue);
        node->ApplyStereo();
        return true;
    }
    if (prop->mName == "Half SBS")
    {
        node->mHalfSbs = *static_cast<const bool*>(newValue);
        node->ApplyStereo();
        return true;
    }
    if (prop->mName == "Eye Separation")
    {
        node->mEyeSeparation = *static_cast<const float*>(newValue);
        node->ApplyStereo();
        return true;
    }
    if (prop->mName == "Convergence")
    {
        node->mConvergence = *static_cast<const float*>(newValue);
        node->ApplyStereo();
        return true;
    }

    // The flips have to reach the tracking thread.
    const bool value = *static_cast<const bool*>(newValue);
    if (prop->mName == "Flip Pitch")
    {
        node->mFlipPitch = value;
    }
    else if (prop->mName == "Flip Yaw")
    {
        node->mFlipYaw = value;
    }
    else if (prop->mName == "Flip Roll")
    {
        node->mFlipRoll = value;
    }
    else
    {
        return false;
    }
    node->ApplyAxisFlips();
    return true;
}

void XrealHead3D::GatherProperties(std::vector<Property>& outProps)
{
    Node3D::GatherProperties(outProps);

    SCOPED_CATEGORY("XREAL Head");

    outProps.push_back(Property(DatumType::Bool,  "Auto Connect",      this, &mAutoConnect));
    outProps.push_back(Property(DatumType::Bool,  "Recenter On Start", this, &mRecenterOnStart));
    outProps.push_back(Property(DatumType::Bool,  "Track Yaw",         this, &mTrackYaw));
    outProps.push_back(Property(DatumType::Bool,  "Track Pitch",       this, &mTrackPitch));
    outProps.push_back(Property(DatumType::Bool,  "Track Roll",        this, &mTrackRoll));
    outProps.push_back(Property(DatumType::Float, "Smoothing Seconds", this, &mSmoothing));
    outProps.push_back(Property(DatumType::Bool,  "Preview In Editor", this, &mPreviewInEditor));
    outProps.push_back(Property(DatumType::Bool,  "Flip Pitch",        this, &mFlipPitch, 1, HandlePropChange));
    outProps.push_back(Property(DatumType::Bool,  "Flip Yaw",          this, &mFlipYaw,   1, HandlePropChange));
    outProps.push_back(Property(DatumType::Bool,  "Flip Roll",         this, &mFlipRoll,  1, HandlePropChange));
    outProps.push_back(Property(DatumType::Bool,  "Stereo 3D",         this, &mStereo,        1, HandlePropChange));
    outProps.push_back(Property(DatumType::Bool,  "Half SBS",          this, &mHalfSbs,       1, HandlePropChange));
    outProps.push_back(Property(DatumType::Bool,  "Switch Glasses To 3D", this, &mSwitchGlasses));
    outProps.push_back(Property(DatumType::Float, "Eye Separation",    this, &mEyeSeparation, 1, HandlePropChange));
    outProps.push_back(Property(DatumType::Float, "Convergence",       this, &mConvergence,   1, HandlePropChange));
}

void XrealHead3D::ApplyAxisFlips()
{
    // (1, -1, -1) is how a 1S reports its axes; see Xreal::Fusion::SetAxisSigns.
    XrealLink::SetAxisSigns(
        mFlipPitch ? -1.0f : 1.0f,
        mFlipYaw ? 1.0f : -1.0f,
        mFlipRoll ? 1.0f : -1.0f);
}

void XrealHead3D::ApplyStereo()
{
    XrealStereo::SetEyeSeparation(mEyeSeparation);
    XrealStereo::SetConvergence(mConvergence);
    XrealStereo::SetHalfWidth(mHalfSbs);
    XrealStereo::SetEnabled(mStereo);
}

void XrealHead3D::Stop()
{
    // Stereo is a setting of the whole renderer, so a scene without a head must not inherit it.
    if (mStereo)
    {
        XrealStereo::SetEnabled(false);
    }
    // Leave the glasses the way they were found.
    if (mSwitchedGlasses)
    {
        XrealControl::SetFullSbs(false);
        mSwitchedGlasses = false;
    }
    mSwitchPending = false;
    Node3D::Stop();
}

void XrealHead3D::UpdateGlassesMode()
{
    // The request can only be sent once the glasses are connected, which may be some time
    // after the scene starts.
    if (!mSwitchPending || !XrealLink::IsTracking())
    {
        return;
    }
    mSwitchPending = false;

    if (mHalfSbs)
    {
        // Nobody has found the request that selects Half SBS, so that one stays a menu job.
        // Asking for the current mode still helps: the log then shows what Half SBS looks
        // like from the glasses' side.
        LogDebug("[XREAL] Half SBS has to be chosen in the glasses' own menu");
        XrealControl::Refresh();
        return;
    }

    XrealControl::SetFullSbs(true);
    mSwitchedGlasses = true;
}

void XrealHead3D::Start()
{
    Node3D::Start();

    ApplyStereo();
    mSwitchPending = mStereo && mSwitchGlasses;
    ApplyAxisFlips();
    if (mAutoConnect)
    {
        XrealLink::Start();
    }
    if (mRecenterOnStart)
    {
        XrealLink::Recenter();
    }
}

void XrealHead3D::Tick(float deltaTime)
{
    Node3D::Tick(deltaTime);
    UpdateGlassesMode();
    ApplyHeadRotation(deltaTime);
}

void XrealHead3D::EditorTick(float deltaTime)
{
    Node3D::EditorTick(deltaTime);

    if (mPreviewInEditor)
    {
        if (!XrealLink::IsStarted())
        {
            ApplyAxisFlips();
            XrealLink::Start();
        }
        ApplyHeadRotation(deltaTime);
    }
}

void XrealHead3D::Recenter()
{
    XrealLink::Recenter();
}

bool XrealHead3D::IsTracking() const
{
    return XrealLink::IsTracking();
}

void XrealHead3D::ApplyHeadRotation(float deltaTime)
{
    // Without the glasses the node keeps whatever rotation it was given, so a scene still
    // works on a desk with a mouse-look script, or on a platform the glasses do not reach.
    if (!XrealLink::IsTracking())
    {
        mHasApplied = false;
        return;
    }

    Xreal::Quat view = XrealLink::GetView();
    if (!(mTrackYaw && mTrackPitch && mTrackRoll))
    {
        Xreal::HeadAngles angles = Xreal::ToAngles(view);
        if (!mTrackYaw)   angles.mYaw = 0.0f;
        if (!mTrackPitch) angles.mPitch = 0.0f;
        if (!mTrackRoll)  angles.mRoll = 0.0f;
        view = Xreal::FromAngles(angles);
    }

    glm::quat target(view.w, view.x, view.y, view.z);

    if (mSmoothing > 0.0f && mHasApplied)
    {
        // The same feel at any frame rate: the gap to the target shrinks to about a third
        // over mSmoothing seconds.
        const float blend = 1.0f - expf(-deltaTime / mSmoothing);
        target = glm::slerp(GetRotationQuat(), target, blend);
    }

    SetRotation(target);
    mHasApplied = true;
}
