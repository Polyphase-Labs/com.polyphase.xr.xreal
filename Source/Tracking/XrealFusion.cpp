#include "Tracking/XrealFusion.h"

#include <cmath>

namespace Xreal
{
    namespace
    {
        const float kGravity = 9.80665f;

        // How hard gravity pulls the orientation back. Higher levels the horizon faster but
        // lets a jolt tilt the view.
        const float kGravityGain = 2.0f;

        // The accelerometer is only believed when it reads within this fraction of 1 g,
        // meaning the head is not accelerating much.
        const float kGravityTolerance = 0.2f;

        // "Still" for measuring the gyroscope's resting error: turning slower than this, with
        // the accelerometer within this much of 1 g, for at least this long.
        const float kStillRate = 0.03f;       // radians per second
        const float kStillAccel = 0.3f;       // metres per second squared
        const float kStillSeconds = 0.5f;

        // A gap longer than this between readings is treated as this long, so a stall in the
        // stream cannot swing the view.
        const float kMaxStep = 0.05f;

        float Length(const Vec3& v)
        {
            return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
        }

        Vec3 Cross(const Vec3& a, const Vec3& b)
        {
            Vec3 out;
            out.x = a.y * b.z - a.z * b.y;
            out.y = a.z * b.x - a.x * b.z;
            out.z = a.x * b.y - a.y * b.x;
            return out;
        }

        Vec3 MakeVec3(float x, float y, float z)
        {
            Vec3 out;
            out.x = x;
            out.y = y;
            out.z = z;
            return out;
        }

        // The rotation that takes unit vector "from" onto unit vector "to" by the shortest way.
        Quat ShortestArc(const Vec3& from, const Vec3& to)
        {
            const float dot = from.x * to.x + from.y * to.y + from.z * to.z;
            Quat q;
            if (dot < -0.9999f)
            {
                // Opposite: any axis at right angles will do. This is the glasses upside down.
                Vec3 axis = Cross(MakeVec3(1.0f, 0.0f, 0.0f), from);
                if (Length(axis) < 0.01f)
                {
                    axis = Cross(MakeVec3(0.0f, 0.0f, 1.0f), from);
                }
                const float len = Length(axis);
                q.w = 0.0f;
                q.x = axis.x / len;
                q.y = axis.y / len;
                q.z = axis.z / len;
                return q;
            }
            const Vec3 c = Cross(from, to);
            q.w = 1.0f + dot;
            q.x = c.x;
            q.y = c.y;
            q.z = c.z;
            return Normalize(q);
        }

        float YawOf(const Quat& q)
        {
            const Vec3 forward = Rotate(q, MakeVec3(0.0f, 0.0f, -1.0f));
            return atan2f(-forward.x, -forward.z);
        }
    }

    Quat Multiply(const Quat& a, const Quat& b)
    {
        Quat out;
        out.w = a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z;
        out.x = a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y;
        out.y = a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x;
        out.z = a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w;
        return out;
    }

    Quat Normalize(const Quat& q)
    {
        const float len = sqrtf(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
        Quat out;
        if (len > 0.0f)
        {
            out.w = q.w / len;
            out.x = q.x / len;
            out.y = q.y / len;
            out.z = q.z / len;
        }
        return out;
    }

    Quat Conjugate(const Quat& q)
    {
        Quat out;
        out.w = q.w;
        out.x = -q.x;
        out.y = -q.y;
        out.z = -q.z;
        return out;
    }

    Vec3 Rotate(const Quat& q, const Vec3& v)
    {
        Quat p;
        p.w = 0.0f;
        p.x = v.x;
        p.y = v.y;
        p.z = v.z;
        const Quat r = Multiply(Multiply(q, p), Conjugate(q));
        return MakeVec3(r.x, r.y, r.z);
    }

    Quat FromAxisAngle(const Vec3& axis, float radians)
    {
        const float half = radians * 0.5f;
        const float s = sinf(half);
        Quat out;
        out.w = cosf(half);
        out.x = axis.x * s;
        out.y = axis.y * s;
        out.z = axis.z * s;
        return out;
    }

    HeadAngles ToAngles(const Quat& q)
    {
        const Vec3 forward = Rotate(q, MakeVec3(0.0f, 0.0f, -1.0f));
        const Vec3 right = Rotate(q, MakeVec3(1.0f, 0.0f, 0.0f));

        HeadAngles angles;
        angles.mYaw = atan2f(-forward.x, -forward.z);
        float up = forward.y;
        if (up > 1.0f) up = 1.0f;
        if (up < -1.0f) up = -1.0f;
        angles.mPitch = asinf(up);
        const Vec3 upward = Rotate(q, MakeVec3(0.0f, 1.0f, 0.0f));
        angles.mRoll = atan2f(right.y, upward.y);
        return angles;
    }

    Quat FromAngles(const HeadAngles& angles)
    {
        const Quat yaw = FromAxisAngle(MakeVec3(0.0f, 1.0f, 0.0f), angles.mYaw);
        const Quat pitch = FromAxisAngle(MakeVec3(1.0f, 0.0f, 0.0f), angles.mPitch);
        const Quat roll = FromAxisAngle(MakeVec3(0.0f, 0.0f, 1.0f), angles.mRoll);
        return Normalize(Multiply(Multiply(yaw, pitch), roll));
    }

    Fusion::Fusion()
    {
        mSign[0] = 1.0f;
        mSign[1] = -1.0f;
        mSign[2] = -1.0f;
    }

    void Fusion::SetAxisSigns(float x, float y, float z)
    {
        mSign[0] = (x < 0.0f) ? -1.0f : 1.0f;
        mSign[1] = (y < 0.0f) ? -1.0f : 1.0f;
        mSign[2] = (z < 0.0f) ? -1.0f : 1.0f;
    }

    void Fusion::Reset()
    {
        mOrientation = Quat();
        mBias = Vec3();
        mYawZero = 0.0f;
        mStillSeconds = 0.0f;
        mLastTimestampNs = 0;
        mHasTimestamp = false;
        mHasPose = false;
        mRecenterPending = true;
    }

    void Fusion::Update(const ImuSample& sample)
    {
        float dt = 0.0f;
        if (mHasTimestamp && sample.mTimestampNs > mLastTimestampNs)
        {
            dt = float(double(sample.mTimestampNs - mLastTimestampNs) * 1e-9);
            if (dt > kMaxStep)
            {
                dt = kMaxStep;
            }
        }
        // A timestamp that goes backwards (the glasses restarted) just restarts the clock.
        mLastTimestampNs = sample.mTimestampNs;
        mHasTimestamp = true;

        const float accelLength = Length(MakeVec3(sample.mAccel[0], sample.mAccel[1], sample.mAccel[2]));
        const bool gravityUsable = fabsf(accelLength - kGravity) < kGravityTolerance * kGravity;

        // Gravity as felt in the head's own axes. At rest the accelerometer reads straight up.
        Vec3 feltUp;
        if (accelLength > 0.0f)
        {
            feltUp.x = mSign[0] * sample.mAccel[0] / accelLength;
            feltUp.y = mSign[1] * sample.mAccel[1] / accelLength;
            feltUp.z = mSign[2] * sample.mAccel[2] / accelLength;
        }

        if (!mHasPose)
        {
            if (!gravityUsable)
            {
                return;
            }
            // Start level with the real horizon, facing wherever the head faces now.
            mOrientation = ShortestArc(feltUp, MakeVec3(0.0f, 1.0f, 0.0f));
            mHasPose = true;
            return;
        }

        if (dt <= 0.0f)
        {
            return;
        }

        const float raw[3] = { sample.mGyro[0], sample.mGyro[1], sample.mGyro[2] };
        Vec3 rate;
        rate.x = mSign[0] * (raw[0] - mBias.x);
        rate.y = mSign[1] * (raw[1] - mBias.y);
        rate.z = mSign[2] * (raw[2] - mBias.z);

        const bool still = Length(rate) < kStillRate && fabsf(accelLength - kGravity) < kStillAccel;
        if (still)
        {
            mStillSeconds += dt;
            if (mStillSeconds > kStillSeconds)
            {
                // Whatever the gyroscope reads while the head is still is its resting error.
                const float blend = (dt < 1.0f) ? dt : 1.0f;
                mBias.x += (raw[0] - mBias.x) * blend;
                mBias.y += (raw[1] - mBias.y) * blend;
                mBias.z += (raw[2] - mBias.z) * blend;
            }
        }
        else
        {
            mStillSeconds = 0.0f;
        }

        if (gravityUsable)
        {
            // Where "up" should be felt if the current orientation were right. The difference
            // from where it is felt becomes a small extra turn toward the truth.
            const Vec3 expectedUp = Rotate(Conjugate(mOrientation), MakeVec3(0.0f, 1.0f, 0.0f));
            const Vec3 error = Cross(feltUp, expectedUp);
            rate.x += kGravityGain * error.x;
            rate.y += kGravityGain * error.y;
            rate.z += kGravityGain * error.z;
        }

        Quat spin;
        spin.w = 0.0f;
        spin.x = rate.x;
        spin.y = rate.y;
        spin.z = rate.z;
        const Quat step = Multiply(mOrientation, spin);
        mOrientation.w += 0.5f * dt * step.w;
        mOrientation.x += 0.5f * dt * step.x;
        mOrientation.y += 0.5f * dt * step.y;
        mOrientation.z += 0.5f * dt * step.z;
        mOrientation = Normalize(mOrientation);

        if (mRecenterPending)
        {
            mYawZero = YawOf(mOrientation);
            mRecenterPending = false;
        }
    }

    Quat Fusion::GetView() const
    {
        if (!mHasPose)
        {
            return Quat();
        }
        const Quat unyaw = FromAxisAngle(MakeVec3(0.0f, 1.0f, 0.0f), -mYawZero);
        return Normalize(Multiply(unyaw, mOrientation));
    }

    void Fusion::Recenter()
    {
        if (mHasPose)
        {
            mYawZero = YawOf(mOrientation);
            mRecenterPending = false;
        }
        else
        {
            mRecenterPending = true;
        }
    }
}
