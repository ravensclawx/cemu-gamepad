#include "input/api/WiiUGamePad/WiiUGamePadMotion.h"

namespace
{
	constexpr float kAccelRawPerG = 8200.0f; // measured (wupstream); the Linux driver says about 7900

	// Which raw axis (0..2) and sign make each axis of SDL's sensor frame (right, up out of the face, towards the
	// player). INFERRED, not measured: the raw accelerometer is taken to report gravity (not the reaction to it, hence
	// the minus signs) in a frame of x right, y towards the top edge, z out of the screen; lying face up it reads z
	// ~ -8200, which both this and the alternatives agree with. For trying others on a real GamePad without
	// rebuilding: WIIU_GAMEPAD_ACCEL_AXES, e.g. "+y,-z,-x" (this default) or "-y,-z,+x".
	struct Axis
	{
		int index;
		float sign;
	};
	// (right and towards-the-player swapped from what was inferred: on a real GamePad, tilting it forward came out
	// as a tilt to the left)
	Axis kAccelAxes[3] = {{1, 1.0f}, {2, -1.0f}, {0, -1.0f}};

	// The gyroscope before it is calibrated: libdrc's order roll (about the top-bottom axis), yaw (about the screen's
	// normal), pitch (about the left-right axis), with the signs of a right-handed frame. INFERRED, as is the scale
	// (raw units per degree a second: a 16-bit +-2000 dps sensor's). Calibrate() measures both.
	Axis kGyroAxes[3] = {{0, -1.0f}, {1, 1.0f}, {2, 1.0f}}; // (swapped as the accelerometer's)
	constexpr float kDefaultGyroRawPerDegree = 16.4f;

	constexpr float kDegToRad = 0.0174532925f;

	void ParseAxesOverride()
	{
		static bool s_parsed = false;
		if (s_parsed)
			return;
		s_parsed = true;
		const char* env = getenv("WIIU_GAMEPAD_ACCEL_AXES");
		if (!env)
			return;
		Axis axes[3];
		int n = 0;
		for (const char* p = env; *p && n < 3; ++p)
		{
			if (*p != '+' && *p != '-')
				continue;
			const char c = p[1];
			if (c < 'x' || c > 'z')
				return;
			axes[n++] = {c - 'x', *p == '-' ? -1.0f : 1.0f};
			++p;
		}
		if (n == 3)
		{
			std::copy(std::begin(axes), std::end(axes), std::begin(kAccelAxes));
			cemuLog_log(LogType::Force, "Wii U GamePad: accelerometer axes from WIIU_GAMEPAD_ACCEL_AXES: {}", env);
		}
	}
} // namespace

WiiUGamePadMotion::WiiUGamePadMotion()
{
	ParseAxesOverride();
}

void WiiUGamePadMotion::AccelToSensorFrame(const int raw[3], float out[3])
{
	for (int i = 0; i < 3; ++i)
		out[i] = kAccelAxes[i].sign * (float)raw[kAccelAxes[i].index] / kAccelRawPerG;
}

void WiiUGamePadMotion::GyroDefault(const float raw[3], float out[3]) const
{
	for (int i = 0; i < 3; ++i)
		out[i] = kGyroAxes[i].sign * raw[kGyroAxes[i].index] / kDefaultGyroRawPerDegree * kDegToRad;
}

void WiiUGamePadMotion::SetCalibration(const GyroCalibration& c)
{
	m_calibration = c;
}

void WiiUGamePadMotion::ResetCalibration()
{
	m_calibration = {};
	std::fill(std::begin(m_ata), std::end(m_ata), 0.0);
	std::fill(std::begin(m_atb), std::end(m_atb), 0.0);
	m_samples = m_lastSolve = 0;
	m_agree = 0;
}

void WiiUGamePadMotion::Feed(const int accel[3], const int gyro[3], float dt)
{
	if (dt <= 0.0f)
		return;
	dt = std::min(dt, 0.1f);

	float a[3];
	AccelToSensorFrame(accel, a);
	float r[3] = {(float)gyro[0], (float)gyro[1], (float)gyro[2]};

	// (the gyro's bias: Cemu's motion handler estimates it, Mahony)
	Calibrate(a, r, dt);

	// into SDL's sensor frame, then as SDLControllerProvider hands SDL's sensors to the motion handler
	float g[3];
	if (m_calibration.valid)
	{
		for (int i = 0; i < 3; ++i)
			g[i] = m_calibration.m[i * 3 + 0] * r[0] + m_calibration.m[i * 3 + 1] * r[1] + m_calibration.m[i * 3 + 2] * r[2];
	}
	else
		GyroDefault(r, g);
	m_handler.processMotionSample(dt, g[0], -g[1], -g[2], -a[0], a[1], a[2]);
}

// The gyroscope against gravity: while the GamePad turns, the gravity vector the accelerometer sees turns the other
// way: da/dt = a x w, with w = M r (r: raw gyro, M: the unknown mapping, rad/s in SDL's frame). Every 50 ms window
// with only gravity on the accelerometer (|a| ~ 1 g) and some turning adds three equations, linear in M's nine
// numbers. Once enough are in, M is solved for and taken to the nearest "one raw axis per axis, one scale" mapping;
// two solutions in a row that agree become the calibration.
void WiiUGamePadMotion::Calibrate(const float a[3], const float r[3], float dt)
{
	// a little smoothing, the same for both so neither lags the other
	const float k = dt / (0.015f + dt);
	for (int i = 0; i < 3; ++i)
	{
		m_smoothA[i] += (a[i] - m_smoothA[i]) * k;
		m_smoothR[i] += (r[i] - m_smoothR[i]) * k;
	}
	if (!m_havePrev)
	{
		std::copy(m_smoothA, m_smoothA + 3, m_winStartA);
		m_havePrev = true;
		return;
	}
	const float mag = sqrtf(m_smoothA[0] * m_smoothA[0] + m_smoothA[1] * m_smoothA[1] + m_smoothA[2] * m_smoothA[2]);
	m_winMinMag = std::min(m_winMinMag, mag);
	m_winMaxMag = std::max(m_winMaxMag, mag);
	for (int i = 0; i < 3; ++i)
		m_winR[i] += m_smoothR[i] * dt;
	m_winT += dt;
	if (m_winT < 0.05f)
		return;

	const float T = m_winT;
	float aMid[3], aDot[3], rMean[3];
	for (int i = 0; i < 3; ++i)
	{
		aMid[i] = 0.5f * (m_smoothA[i] + m_winStartA[i]);
		aDot[i] = (m_smoothA[i] - m_winStartA[i]) / T;
		rMean[i] = (float)(m_winR[i] / T);
	}
	const bool onlyGravity = m_winMinMag > 0.92f && m_winMaxMag < 1.08f;
	const float turn = sqrtf(aDot[0] * aDot[0] + aDot[1] * aDot[1] + aDot[2] * aDot[2]);
	std::copy(m_smoothA, m_smoothA + 3, m_winStartA);
	m_winR[0] = m_winR[1] = m_winR[2] = 0.0;
	m_winT = 0.0f;
	m_winMinMag = 9.0f;
	m_winMaxMag = 0.0f;
	if (!onlyGravity || turn < 0.2f || turn > 4.0f)
		return;

	// [a]x M r = da/dt: row i, unknown M[j][l] -> cross[i][j] * r[l]
	const float cross[3][3] = {{0.0f, -aMid[2], aMid[1]}, {aMid[2], 0.0f, -aMid[0]}, {-aMid[1], aMid[0], 0.0f}};
	for (int i = 0; i < 3; ++i)
	{
		double row[9];
		for (int j = 0; j < 3; ++j)
			for (int l = 0; l < 3; ++l)
				row[j * 3 + l] = (double)cross[i][j] * rMean[l];
		for (int p = 0; p < 9; ++p)
		{
			m_atb[p] += row[p] * aDot[i];
			for (int q = 0; q < 9; ++q)
				m_ata[p * 9 + q] += row[p] * row[q];
		}
	}
	m_samples++;
	if (m_samples < 120 || m_samples - m_lastSolve < 60)
		return;
	m_lastSolve = m_samples;

	float mFull[9];
	if (!Solve(mFull))
		return;
	// nearest "one raw axis each, with a sign, one scale"
	float snap[9]{};
	int used = 0;
	float scale = 0.0f;
	for (int i = 0; i < 3; ++i)
	{
		int best = 0;
		for (int l = 1; l < 3; ++l)
			if (fabsf(mFull[i * 3 + l]) > fabsf(mFull[i * 3 + best]))
				best = l;
		const float v = fabsf(mFull[i * 3 + best]);
		for (int l = 0; l < 3; ++l)
			if (l != best && fabsf(mFull[i * 3 + l]) * 2.5f > v)
				return; // not clearly one axis
		if (used & (1 << best))
			return;
		used |= 1 << best;
		snap[i * 3 + best] = mFull[i * 3 + best] > 0.0f ? 1.0f : -1.0f;
		scale += v / 3.0f;
	}
	for (float& v : snap)
		v *= scale;
	bool same = m_agree > 0;
	for (int p = 0; p < 9 && same; ++p)
		same = (snap[p] == 0.0f) == (m_lastSnap[p] == 0.0f) && (snap[p] == 0.0f || (snap[p] > 0.0f) == (m_lastSnap[p] > 0.0f));
	if (same && fabsf(scale - m_lastScale) > 0.05f * scale)
		same = false;
	std::copy(snap, snap + 9, m_lastSnap);
	m_lastScale = scale;
	m_agree = same ? m_agree + 1 : 1;
	if (m_agree < 2)
		return;
	GyroCalibration c;
	std::copy(snap, snap + 9, c.m);
	c.valid = true;
	bool changed = !m_calibration.valid;
	for (int p = 0; p < 9 && !changed; ++p)
		changed = fabsf(c.m[p] - m_calibration.m[p]) > 0.02f * scale;
	if (changed)
	{
		m_calibration = c;
		m_calibrationChanged = true;
		cemuLog_log(LogType::Force, "Wii U GamePad: gyroscope calibrated against gravity: {:.1f} raw per degree/s, rows [{:.6f} {:.6f} {:.6f}] [{:.6f} {:.6f} {:.6f}] [{:.6f} {:.6f} {:.6f}]",
					kDegToRad / scale, c.m[0], c.m[1], c.m[2], c.m[3], c.m[4], c.m[5], c.m[6], c.m[7], c.m[8]);
	}
}

// the normal equations, by Gaussian elimination with partial pivoting; false if they are not yet determined
bool WiiUGamePadMotion::Solve(float m[9]) const
{
	double A[9][10];
	double maxDiag = 0.0;
	for (int p = 0; p < 9; ++p)
	{
		for (int q = 0; q < 9; ++q)
			A[p][q] = m_ata[p * 9 + q];
		A[p][9] = m_atb[p];
		maxDiag = std::max(maxDiag, A[p][p]);
	}
	if (maxDiag <= 0.0)
		return false;
	for (int c = 0; c < 9; ++c)
	{
		int piv = c;
		for (int r = c + 1; r < 9; ++r)
			if (fabs(A[r][c]) > fabs(A[piv][c]))
				piv = r;
		if (fabs(A[piv][c]) < maxDiag * 1e-4) // (an axis the GamePad has hardly been turned about)
			return false;
		if (piv != c)
			for (int q = 0; q < 10; ++q)
				std::swap(A[c][q], A[piv][q]);
		for (int r = 0; r < 9; ++r)
		{
			if (r == c)
				continue;
			const double f = A[r][c] / A[c][c];
			for (int q = c; q < 10; ++q)
				A[r][q] -= f * A[c][q];
		}
	}
	for (int p = 0; p < 9; ++p)
		m[p] = (float)(A[p][9] / A[p][p]);
	return true;
}
