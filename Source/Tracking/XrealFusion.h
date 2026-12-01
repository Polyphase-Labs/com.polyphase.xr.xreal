#pragma once

// Turns the glasses' raw motion readings into a head orientation.
//
// The orientation is in Polyphase's own space: x right, y up, looking down -z. It is three
// degrees of freedom: where the head points, not where it is.
//
// How it works: the gyroscope is integrated to follow fast movement, and the accelerometer,
// which feels gravity, slowly pulls pitch and roll back to true whenever the head is not being
// shaken. Nothing corrects yaw (the glasses' compass is not usable), so heading drifts slowly;
// the gyroscope's resting error is measured whenever the head is still to keep that drift small,
// and Recenter() is there for the rest.
//
// This file has no engine dependencies so it can be tested on its own.

#include "Tracking/XrealProtocol.h"

namespace Xreal
{
    struct Quat
    {
        float w = 1.0f;
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
    };

    struct Vec3
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
    };

    Quat Multiply(const Quat& a, const Quat& b);
    Quat Normalize(const Quat& q);
    Quat Conjugate(const Quat& q);
    Vec3 Rotate(const Quat& q, const Vec3& v);
    Quat FromAxisAngle(const Vec3& axis, float radians);

    // Angles of an orientation, in radians.
    //   yaw    positive turning left
    //   pitch  positive looking up
    //   roll   positive tilting the head toward the left shoulder
    struct HeadAngles
    {
        float mYaw = 0.0f;
        float mPitch = 0.0f;
        float mRoll = 0.0f;
    };

    HeadAngles ToAngles(const Quat& q);
    Quat FromAngles(const HeadAngles& angles);

    class Fusion
    {
    public:
        Fusion();

        // How each axis of the glasses' sensor maps onto Polyphase's axes: +1 or -1 for x, y, z.
        // The default (1, -1, -1) is what was measured on a 1S. If a head movement turns the
        // camera the wrong way, flip that axis here: x is pitch, y is yaw, z is roll.
        void SetAxisSigns(float x, float y, float z);

        void Reset();
        void Update(const ImuSample& sample);

        // False until the first reading with a trustworthy gravity direction has arrived.
        bool HasPose() const { return mHasPose; }

        // Head orientation with gravity as down and heading measured from wherever the head
        // pointed at the last Recenter() (or at the first reading).
        Quat GetView() const;

        // Makes the current heading "straight ahead". Pitch and roll are left alone, so the
        // horizon stays level.
        void Recenter();

        // The gyroscope's measured resting error, radians per second, in sensor axes.
        Vec3 GetGyroBias() const { return mBias; }

    private:
        Quat mOrientation;
        Vec3 mBias;
        float mSign[3];
        float mYawZero = 0.0f;
        float mStillSeconds = 0.0f;
        uint64_t mLastTimestampNs = 0;
        bool mHasTimestamp = false;
        bool mHasPose = false;
        bool mRecenterPending = true;
    };
}
