#pragma once

#include "input/motion/MotionHandler.h"

// Motion for the real Wii U GamePad: its raw accelerometer and gyroscope (from the input report) into Cemu's motion
// handling, the way SDL's gamepad sensors go in (SDLControllerProvider): first into SDL's sensor frame (+X right,
// +Y up out of the GamePad's face, +Z towards the player; m/s^2-like and rad/s), then the same conversion.
//
// What is known and what is inferred (to verify on a real GamePad):
//  - accelerometer: 16-bit, about 8200 raw per g (measured with wupstream; the Linux driver's comment says ~7900);
//    lying face up its z reads about -8200. The x/y axes and the signs below are inferred (kAccelAxes).
//  - gyroscope: 24-bit; libdrc names the three values roll, yaw, pitch. Its scale is NOT known. A default (kGyroAxes,
//    kDefaultGyroRawPerDegree) is used until the GamePad has been moved around a little: then the mapping is measured
//    against gravity (Calibrate below) and kept in Cemu's settings.
class WiiUGamePadMotion
{
  public:
	struct GyroCalibration
	{
		float m[9]; // raw gyro -> SDL frame rad/s, row-major
		bool valid = false;
	};

	WiiUGamePadMotion();

	// one input report: raw accel/gyro, seconds since the last one
	void Feed(const int accel[3], const int gyro[3], float dt);
	MotionSample GetSample()
	{
		return m_handler.getMotionSample();
	}

	const GyroCalibration& GetCalibration() const
	{
		return m_calibration;
	}
	void SetCalibration(const GyroCalibration& c);
	void ResetCalibration();
	bool IsCalibrated() const
	{
		return m_calibration.valid;
	}
	// set when a new calibration was measured (cleared by the caller once saved)
	bool TakeCalibrationChanged()
	{
		bool r = m_calibrationChanged;
		m_calibrationChanged = false;
		return r;
	}

	static void AccelToSensorFrame(const int raw[3], float out[3]); // in g

  private:
	void GyroDefault(const float raw[3], float out[3]) const;
	void Calibrate(const float a[3], const float r[3], float dt);
	bool Solve(float m[9]) const;

	WiiUMotionHandler m_handler;
	GyroCalibration m_calibration{};
	bool m_calibrationChanged = false;

	// calibration: the gravity vector's rotation against the raw gyro, least squares (normal equations, 9 unknowns)
	float m_smoothA[3]{};
	float m_smoothR[3]{};
	bool m_havePrev = false;
	float m_winStartA[3]{};
	double m_winR[3]{};
	float m_winT = 0.0f;
	float m_winMinMag = 9.0f, m_winMaxMag = 0.0f;
	double m_ata[81]{};
	double m_atb[9]{};
	uint32 m_samples = 0;
	uint32 m_lastSolve = 0;
	float m_lastSnap[9]{};
	float m_lastScale = 0.0f;
	int m_agree = 0;
};
