#ifndef BNO055_H
#define BNO055_H

#include <Arduino.h>
#include <Wire.h>
#include "orientation.h"

// Adapted from Nathan Hartmann's BNO055 driver.
struct BNO055Vector { float x = 0, y = 0, z = 0; };

namespace BNOInternal {
    enum class PageNumber : uint8_t {
        Page0 = 0x00,
        Page1 = 0x01,
    };
};

class BNO055CalibrationStatus {
    public:
        BNO055CalibrationStatus();
        BNO055CalibrationStatus(const uint8_t rawRegisterValue);
        BNO055CalibrationStatus(const uint8_t systemCalibration, const uint8_t gyroscopeCalibration,
                                const uint8_t accelerometerCalibration, const uint8_t magnetometerCalibration);
        void setCalibrationStatus(const uint8_t rawRegisterValue);
        const uint8_t getSystemCalibrationStatus() const;
        const uint8_t getGyroscopeCalibrationStatus() const;
        const uint8_t getAccelerometerCalibrationStatus() const;
        const uint8_t getMagnetometerCalibrationStatus() const;

    private:
        uint8_t rawRegisterValue;
};

class BNO055SystemCodes {
    public:
        BNO055SystemCodes();
        BNO055SystemCodes(int status, int error);
        bool setSystemCodes(int status, int error);
        bool areCodesValid() const;
        int getStatus() const;
        int getError() const;

    private:
        int status;
        int error;
};

class BNO055 {
    public:
        BNO055();
        bool begin();
        bool getSystemCodes(BNO055SystemCodes& systemCodes);
        bool getDiagnostics(uint8_t& chipId, uint8_t& mode, uint8_t& power,
                            uint8_t& clock, uint8_t& trigger, uint8_t& selfTest);
        bool getOrientation(Orientation& orientation);
        bool getCalibrationStatus(BNO055CalibrationStatus& calibrationStatus);
        int getOperatingMode();
        bool tareOrientation();
        static constexpr size_t CALIBRATION_PROFILE_SIZE = 22;
        bool readCalibrationProfile(uint8_t* profile);
        bool writeCalibrationProfile(const uint8_t* profile);
        bool getGravity(BNO055Vector& vector);
        bool getLinearAcceleration(BNO055Vector& vector);
        bool getAngularVelocity(BNO055Vector& vector); // degrees/second

    private:
        BNOInternal::PageNumber currentPageNumber;
        // Euler registers use 16 counts per degree.
        int eulerAngleLSBToUnitConversion;
        Orientation zeroOrientation;

        bool getVector(uint8_t address, float scale, BNO055Vector& vector);
        bool readRegister(BNOInternal::PageNumber pageNum, uint8_t registerAddress, int numBytes, uint8_t* buffer);
        bool writeRegister(BNOInternal::PageNumber pageNum, uint8_t registerAddress, int numBytes, uint8_t* buffer);
        bool writeRegister(BNOInternal::PageNumber pageNum, uint8_t registerAddress, uint8_t byte);
        bool setPageNum(BNOInternal::PageNumber pageNum);
};

#endif
