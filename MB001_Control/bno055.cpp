// Adapted from Nathan Hartmann's supplied implementation. See README.
#include "bno055.h"

// device constants
#define I2C_ADDR 0x28
#define BNO055_CHIP_ID 0xA0
#define ACCELEROMETER_CHIP_ID 0xFB
#define MAGNETOMETER_CHIP_ID 0x32
#define GYROSCOPE_CHIP_ID 0x0F

// operating modes
#define OPERATION_MODE_CONFIG 0x00
#define OPERATION_MODE_ACCONLY 0x01
#define OPERATION_MODE_MAGONLY 0x02
#define OPERATION_MODE_GYRONLY 0x03
#define OPERATION_MODE_ACCMAG 0x04
#define OPERATION_MODE_ACCGYRO 0x05
#define OPERATION_MODE_MAGGYRO 0x06
#define OPERATION_MODE_AMG 0x07
#define OPERATION_MODE_IMU 0x08
#define OPERATION_MODE_COMPASS 0x09
#define OPERATION_MODE_M4G 0x0A
#define OPERATION_MODE_NDOF_FMC_OFF 0x0B
#define OPERATION_MODE_NDOF 0x0C

// addresses
#define CHIP_ID_ADDR 0x00
#define ACCEL_ID_ADDR 0x01
#define MAG_ID_ADDR 0x02
#define GYRO_ID_ADDR 0x03
#define SW_REV_ID_LSB_ADDR 0x04
#define SW_REV_ID_MSB_ADDR 0x05
#define PAGE_ID_ADDR 0x07
#define EULER_X_LSB_ADDR 0x1A
#define EULER_X_MSB_ADDR 0x1B
#define EULER_Y_LSB_ADDR 0x1C
#define EULER_Y_MSB_ADDR 0x1D
#define EULER_Z_LSB_ADDR 0x1E
#define EULER_Z_MSB_ADDR 0x1F
#define CALIB_STAT_ADDR 0x35
#define SYS_STATUS_ADDR 0x39
#define SYS_ERROR_ADDR 0x3A
#define SYS_TRIGGER_ADDR 0x3F
#define OPR_MODE_ADDR 0x3D

BNO055CalibrationStatus::BNO055CalibrationStatus() : rawRegisterValue(0) {}

BNO055CalibrationStatus::BNO055CalibrationStatus(const uint8_t rawRegisterValue) {
    this->setCalibrationStatus(rawRegisterValue);
}

BNO055CalibrationStatus::BNO055CalibrationStatus(const uint8_t systemCalibration, const uint8_t gyroscopeCalibration,
const uint8_t accelerometerCalibration, const uint8_t magnetometerCalibration) {
    uint8_t condensedRegisterValue = (systemCalibration << 6) | (gyroscopeCalibration << 4) |
        (accelerometerCalibration << 2) | magnetometerCalibration;
    this->setCalibrationStatus(condensedRegisterValue);
}

void BNO055CalibrationStatus::setCalibrationStatus(const uint8_t rawRegisterValue) {
    this->rawRegisterValue = rawRegisterValue;
}

const uint8_t BNO055CalibrationStatus::getSystemCalibrationStatus() const {
    return (this->rawRegisterValue & 0xC0) >> 6;
}

const uint8_t BNO055CalibrationStatus::getGyroscopeCalibrationStatus() const {
    return (this->rawRegisterValue & 0x30) >> 4;
}

const uint8_t BNO055CalibrationStatus::getAccelerometerCalibrationStatus() const {
    return (this->rawRegisterValue & 0x0C) >> 2;
}

const uint8_t BNO055CalibrationStatus::getMagnetometerCalibrationStatus() const {
    return this->rawRegisterValue & 0x03;
}



BNO055SystemCodes::BNO055SystemCodes() : status(-1), error(-1) {}

BNO055SystemCodes::BNO055SystemCodes(int status, int error) {
    this->setSystemCodes(status, error);
}

bool BNO055SystemCodes::setSystemCodes(int status, int error) {
    if (status < 0 || status > 6) {
        this->status = -1;
    } else {
        this->status = status;
    }
    if (error < 0 || error > 10) {
        this->error = -1;
    } else {
        this->error = error;
    }
    return this->areCodesValid();
}

bool BNO055SystemCodes::areCodesValid() const {
    if (this->status == -1 or this->error == -1) {
        return false;
    }
    return true;
}

int BNO055SystemCodes::getStatus() const {
    if (this->status < 0 || this->status > 6) {
        return -1;
    }
    return this->status;
}

int BNO055SystemCodes::getError() const {
    if (this->error < 0 || this->error > 10) {
        return -1;
    }
    return this->error;
}



BNO055::BNO055() :
    currentPageNumber(BNOInternal::PageNumber::Page0),
    eulerAngleLSBToUnitConversion(16),
    zeroOrientation(Orientation()) {}

bool BNO055::begin() {
    // Force page zero even if the device was left on another page.
    Wire.beginTransmission(I2C_ADDR);
    Wire.write(uint8_t(PAGE_ID_ADDR)); Wire.write(uint8_t(0));
    if (Wire.endTransmission() != 0) return false;
    currentPageNumber = BNOInternal::PageNumber::Page0;
    if (!writeRegister(BNOInternal::PageNumber::Page0, OPR_MODE_ADDR, OPERATION_MODE_CONFIG)) return false;
    delay(25);
    zeroOrientation = Orientation();
    // Reset before applying the sensor configuration.
    if (!this->writeRegister(BNOInternal::PageNumber::Page0, SYS_TRIGGER_ADDR, 0x20)) {
        return false;
    }
    delay(1000);

    // Check the sensor IDs before configuring it.
    union chipIDs {
        struct {
            uint8_t BNO055ChipID;
            uint8_t accelerometerChipID;
            uint8_t magnetometerChipID;
            uint8_t gyroscopeChipID;
        };
        uint8_t rawBuffer[4];
    } chipIDs;
    if (!this->readRegister(BNOInternal::PageNumber::Page0, CHIP_ID_ADDR, 4, chipIDs.rawBuffer)) {
        return false;
    }
    if (
        chipIDs.BNO055ChipID != BNO055_CHIP_ID ||
        chipIDs.accelerometerChipID != ACCELEROMETER_CHIP_ID ||
        chipIDs.magnetometerChipID != MAGNETOMETER_CHIP_ID ||
        chipIDs.gyroscopeChipID != GYROSCOPE_CHIP_ID
    ) {
        return false;
    }

    // Use m/s^2, degrees/s, degrees, and the Windows axis convention.
    if (!writeRegister(BNOInternal::PageNumber::Page0, 0x3B, uint8_t(0))) return false;
    // The Adafruit breakout has an external crystal.
    if (!this->writeRegister(BNOInternal::PageNumber::Page0, SYS_TRIGGER_ADDR, 0x80)) {
        return false;
    }

    delay(10);

    // IMU mode uses the accelerometer and gyro.
    if (!this->writeRegister(BNOInternal::PageNumber::Page0, OPR_MODE_ADDR, OPERATION_MODE_IMU)) {
        return false;
    }

    delay(25);
    return getOperatingMode() == OPERATION_MODE_IMU;
}

bool BNO055::readCalibrationProfile(uint8_t* profile) {
    if (!writeRegister(BNOInternal::PageNumber::Page0, OPR_MODE_ADDR, OPERATION_MODE_CONFIG))
        return false;
    delay(25);
    bool readOK = readRegister(BNOInternal::PageNumber::Page0, 0x55,
                               CALIBRATION_PROFILE_SIZE, profile);
    bool resumeOK = writeRegister(BNOInternal::PageNumber::Page0,
                                  OPR_MODE_ADDR, OPERATION_MODE_IMU);
    delay(25);
    return readOK && resumeOK && getOperatingMode() == OPERATION_MODE_IMU;
}

bool BNO055::writeCalibrationProfile(const uint8_t* profile) {
    if (!writeRegister(BNOInternal::PageNumber::Page0, OPR_MODE_ADDR, OPERATION_MODE_CONFIG))
        return false;
    delay(25);
    bool writeOK = writeRegister(BNOInternal::PageNumber::Page0, 0x55,
                                 CALIBRATION_PROFILE_SIZE,
                                 const_cast<uint8_t*>(profile));
    bool resumeOK = writeRegister(BNOInternal::PageNumber::Page0,
                                  OPR_MODE_ADDR, OPERATION_MODE_IMU);
    delay(25);
    return writeOK && resumeOK && getOperatingMode() == OPERATION_MODE_IMU;
}

bool BNO055::getDiagnostics(uint8_t& chipId, uint8_t& mode, uint8_t& power,
                            uint8_t& clock, uint8_t& trigger, uint8_t& selfTest) {
    return readRegister(BNOInternal::PageNumber::Page0, CHIP_ID_ADDR, 1, &chipId) &&
           readRegister(BNOInternal::PageNumber::Page0, OPR_MODE_ADDR, 1, &mode) &&
           readRegister(BNOInternal::PageNumber::Page0, 0x3E, 1, &power) &&
           readRegister(BNOInternal::PageNumber::Page0, 0x38, 1, &clock) &&
           readRegister(BNOInternal::PageNumber::Page0, SYS_TRIGGER_ADDR, 1, &trigger) &&
           readRegister(BNOInternal::PageNumber::Page0, 0x36, 1, &selfTest);
}

bool BNO055::getSystemCodes(BNO055SystemCodes& systemCodes) {
    uint8_t status;
    if (!this->readRegister(BNOInternal::PageNumber::Page0, SYS_STATUS_ADDR, 1, &status)) {
        return false;
    }
    uint8_t error;
    if (!this->readRegister(BNOInternal::PageNumber::Page0, SYS_ERROR_ADDR, 1, &error)) {
        return false;
    }
    return systemCodes.setSystemCodes(status, error);
}

bool BNO055::getOrientation(Orientation& orientation) {
    uint8_t buffer[6];
    if (!this->readRegister(BNOInternal::PageNumber::Page0, EULER_X_LSB_ADDR, 6, buffer)) {
        return false;
    }
    float yaw =      int16_t((buffer[1] << 8) + buffer[0]) / float(this->eulerAngleLSBToUnitConversion);
    float roll = int16_t((buffer[3] << 8) | buffer[2]) / float(this->eulerAngleLSBToUnitConversion);
    float pitch = int16_t((buffer[5] << 8) | buffer[4]) / float(this->eulerAngleLSBToUnitConversion);
    orientation.setNormalizedOrientation(yaw, pitch, roll);

    orientation.difference(this->zeroOrientation);
    return true;
}

bool BNO055::getCalibrationStatus(BNO055CalibrationStatus& calibrationStatus) {
    uint8_t buffer;
    if (!this->readRegister(BNOInternal::PageNumber::Page0, CALIB_STAT_ADDR, 1, &buffer)) {
        return false;
    }
    calibrationStatus.setCalibrationStatus(buffer);
    return true;
}

int BNO055::getOperatingMode() {
    uint8_t buffer;
    if (!this->readRegister(BNOInternal::PageNumber::Page0, OPR_MODE_ADDR, 1, &buffer)) {
        return -1;
    }
    return buffer;
}

bool BNO055::tareOrientation() {
    uint8_t buffer[6];
    if (!this->readRegister(BNOInternal::PageNumber::Page0, EULER_X_LSB_ADDR, 6, buffer)) {
        return false;
    }
    float yaw =      int16_t((buffer[1] << 8) + buffer[0]) / float(this->eulerAngleLSBToUnitConversion);
    float roll = int16_t((buffer[3] << 8) | buffer[2]) / float(this->eulerAngleLSBToUnitConversion);
    float pitch = int16_t((buffer[5] << 8) | buffer[4]) / float(this->eulerAngleLSBToUnitConversion);
    this->zeroOrientation.setNormalizedOrientation(yaw, pitch, roll);
    return true;
}

bool BNO055::readRegister(BNOInternal::PageNumber pageNum, uint8_t registerAddress, int numBytes, uint8_t* buffer) {
    if (!this->setPageNum(pageNum)) {
        return false;
    }
    Wire.beginTransmission(I2C_ADDR);
    if (Wire.write(registerAddress) != 1) {
        return false;
    }
    if (Wire.endTransmission(false) != 0) {
        return false;
    }
    if (Wire.requestFrom(uint8_t(I2C_ADDR), size_t(numBytes), true) != numBytes) {
        return false;
    }
    if (Wire.readBytes(buffer, numBytes) != numBytes) {
        return false;
    }
    return true;
}

bool BNO055::writeRegister(BNOInternal::PageNumber pageNum, uint8_t registerAddress, uint8_t byte) {
    uint8_t buffer[1] = {byte};
    return this->writeRegister(pageNum, registerAddress, 1, buffer);
}

bool BNO055::writeRegister(BNOInternal::PageNumber pageNum, uint8_t registerAddress, int numBytes, uint8_t* buffer) {
    if (!this->setPageNum(pageNum)) {
        return false;
    }
    Wire.beginTransmission(I2C_ADDR);
    if (Wire.write(registerAddress) != 1) {
        return false;
    }
    if (Wire.write(buffer, numBytes) != numBytes) {
        return false;
    }
    if (Wire.endTransmission() != 0) {
        return false;
    }
    return true;
}

bool BNO055::setPageNum(BNOInternal::PageNumber pageNum) {
    if (pageNum != this->currentPageNumber) {
        Wire.beginTransmission(I2C_ADDR);
        Wire.write(PAGE_ID_ADDR);
        Wire.write(uint8_t(pageNum));
        if (Wire.endTransmission() != 0) {
            return false;
        }
        this->currentPageNumber = pageNum;
    }
    return true;
}

bool BNO055::getVector(uint8_t address, float scale, BNO055Vector& vector) {
    uint8_t bytes[6];
    if (!readRegister(BNOInternal::PageNumber::Page0, address, 6, bytes)) return false;
    vector.x = int16_t(uint16_t(bytes[0]) | (uint16_t(bytes[1]) << 8)) / scale;
    vector.y = int16_t(uint16_t(bytes[2]) | (uint16_t(bytes[3]) << 8)) / scale;
    vector.z = int16_t(uint16_t(bytes[4]) | (uint16_t(bytes[5]) << 8)) / scale;
    return true;
}
bool BNO055::getGravity(BNO055Vector& v) { return getVector(0x2E, 100, v); }
bool BNO055::getLinearAcceleration(BNO055Vector& v) { return getVector(0x28, 100, v); }
bool BNO055::getAngularVelocity(BNO055Vector& v) { return getVector(0x14, 16, v); }
