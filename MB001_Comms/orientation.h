#pragma once

// Only the orientation helpers used by Nathan's driver are needed here.
struct Orientation {
    float yaw = 0, pitch = 0, roll = 0; // degrees
    static float wrap(float a) {
        while (a > 180) a -= 360;
        while (a <= -180) a += 360;
        return a;
    }
    void setNormalizedOrientation(float y, float p, float r) {
        yaw = wrap(y); pitch = wrap(p); roll = wrap(r);
    }
    void difference(const Orientation& other) {
        setNormalizedOrientation(yaw-other.yaw, pitch-other.pitch, roll-other.roll);
    }
};
