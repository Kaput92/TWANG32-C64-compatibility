/*
	Digital joystick input (Commodore 64 / Amiga DB9), emulating the analog
	tilt/wobble values the game loop expects from the MPU6050 path (see
	getInput() in TWANG32.ino), so the rest of the game (movement physics,
	attack timing) is untouched.

	Pin numbers are normally set in config.h (DB9_PIN_UP/DOWN/LEFT/RIGHT/FIRE).
	This class is always instantiated (like Twang_MPU) regardless of which
	input path is active, so fallback defaults are provided below in case
	config.h didn't set them (e.g. USE_DB9_JOYSTICK disabled).
*/
#ifndef TWANG_DB9JOYSTICK_H
	#define TWANG_DB9JOYSTICK_H

#ifndef DB9_PIN_UP
	#define DB9_PIN_UP 32
#endif
#ifndef DB9_PIN_DOWN
	#define DB9_PIN_DOWN 33
#endif
#ifndef DB9_PIN_LEFT
	#define DB9_PIN_LEFT 13
#endif
#ifndef DB9_PIN_RIGHT
	#define DB9_PIN_RIGHT 14
#endif
#ifndef DB9_PIN_FIRE
	#define DB9_PIN_FIRE 27
#endif

#define DB9_DEBOUNCE_MS        20    // ms a pin must be stable before its state is trusted
#define DB9_RELEASE_DECAY      0.85  // per-update multiplier used for release AND soft-reversal
#define DB9_ZERO_EPSILON       0.5   // below this magnitude, snap currentValue to 0
#define DB9_FIRE_PULSE_CYCLES  2     // update() calls the wobble spike stays high for
#define DB9_FIRE_WOBBLE_VALUE  40000 // must stay above MAX_ATTACK_THRESHOLD (settings.h)

class Twang_DB9Joystick
{
	public:
		void begin();
		void update();       // call once per getInput() cycle (~60Hz, driven by millis())
		int16_t getTilt();   // ready for joystickTilt, -90..+90
		int getWobble();     // one-shot spike, compare against attack_threshold
		bool getRawLeft();   // debounced, reserved for future combos/cheats
		bool getRawRight();
		bool getRawUp();     // debounced raw pin states, exposed for wiring diagnostics
		bool getRawDown();
		bool getRawFire();

	private:
		struct DebouncedInput {
			uint8_t  pin;
			bool     stableState;
			bool     lastRawState;
			uint32_t lastChangeMs;
		};

		DebouncedInput _inUp    = { DB9_PIN_UP,    false, false, 0 };
		DebouncedInput _inDown  = { DB9_PIN_DOWN,  false, false, 0 };
		DebouncedInput _inLeft  = { DB9_PIN_LEFT,  false, false, 0 };
		DebouncedInput _inRight = { DB9_PIN_RIGHT, false, false, 0 };
		DebouncedInput _inFire  = { DB9_PIN_FIRE,  false, false, 0 };

		int8_t   _activeDirection = 0;   // -1/0/+1, direction the acceleration curve is timing
		uint32_t _pressStartMs = 0;
		float    _currentValue = 0;      // -90..+90, smoothed tilt

		bool    _firePrevStable = false;
		uint8_t _firePulseCyclesLeft = 0;
		int     _wobbleThisFrame = 0;

		bool readDebounced(DebouncedInput &in);
		int16_t lookupAcceleration(uint32_t heldMs);
};

void Twang_DB9Joystick::begin()
{
	pinMode(_inUp.pin, INPUT_PULLUP);
	pinMode(_inDown.pin, INPUT_PULLUP);
	pinMode(_inLeft.pin, INPUT_PULLUP);
	pinMode(_inRight.pin, INPUT_PULLUP);
	pinMode(_inFire.pin, INPUT_PULLUP);
}

bool Twang_DB9Joystick::readDebounced(DebouncedInput &in)
{
	bool raw = (digitalRead(in.pin) == LOW); // switch closes to GND when pressed
	uint32_t now = millis();

	if (raw != in.lastRawState) {
		in.lastRawState = raw;
		in.lastChangeMs = now;
	} else if (now - in.lastChangeMs >= DB9_DEBOUNCE_MS) {
		in.stableState = raw;
	}
	return in.stableState;
}

int16_t Twang_DB9Joystick::lookupAcceleration(uint32_t heldMs)
{
	// ms held -> intensity 0..90, interpolated linearly between points
	static const uint16_t curveMs[]  = {  0,  40,  80, 120, 160, 200, 240, 280, 320, 360, 400 };
	static const uint16_t curveVal[] = {  0,   5,  12,  22,  35,  50,  65,  78,  86,  90,  90 };
	const uint8_t points = sizeof(curveMs) / sizeof(curveMs[0]);

	if (heldMs >= curveMs[points - 1]) return curveVal[points - 1];

	for (uint8_t i = 1; i < points; i++) {
		if (heldMs < curveMs[i]) {
			uint32_t span = curveMs[i] - curveMs[i - 1];
			uint32_t into = heldMs - curveMs[i - 1];
			return curveVal[i - 1] + ((curveVal[i] - curveVal[i - 1]) * into) / span;
		}
	}
	return curveVal[points - 1];
}

void Twang_DB9Joystick::update()
{
	bool up   = readDebounced(_inUp);
	bool down = readDebounced(_inDown);
	readDebounced(_inLeft);   // debounced but no effect yet, reserved for future combos
	readDebounced(_inRight);

	uint32_t now = millis();
	int8_t desiredSign = (up && !down) ? 1 : ((down && !up) ? -1 : 0);

	if (desiredSign != 0) {
		if (_activeDirection == 0 || _activeDirection == desiredSign) {
			if (_activeDirection != desiredSign) {
				_activeDirection = desiredSign;
				_pressStartMs = now;
			}
			_currentValue = desiredSign * lookupAcceleration(now - _pressStartMs);
		} else {
			// opposite direction pressed without releasing: brake through zero first
			_currentValue *= DB9_RELEASE_DECAY;
			if ((_currentValue < 0 ? -_currentValue : _currentValue) < DB9_ZERO_EPSILON) {
				_currentValue = 0;
				_activeDirection = desiredSign;
				_pressStartMs = now;
			}
		}
	} else {
		_currentValue *= DB9_RELEASE_DECAY;
		if ((_currentValue < 0 ? -_currentValue : _currentValue) < DB9_ZERO_EPSILON) {
			_currentValue = 0;
			_activeDirection = 0;
		}
	}

	// FIRE: one wobble pulse per press, edge-detected on the debounced state
	bool fireNow = readDebounced(_inFire);
	if (fireNow && !_firePrevStable) {
		_firePulseCyclesLeft = DB9_FIRE_PULSE_CYCLES;
	}
	_firePrevStable = fireNow;

	_wobbleThisFrame = (_firePulseCyclesLeft > 0) ? DB9_FIRE_WOBBLE_VALUE : 0;
	if (_firePulseCyclesLeft > 0) {
		_firePulseCyclesLeft--;
	}
}

int16_t Twang_DB9Joystick::getTilt()
{
	return (int16_t)_currentValue;
}

int Twang_DB9Joystick::getWobble()
{
	return _wobbleThisFrame;
}

bool Twang_DB9Joystick::getRawLeft()
{
	return _inLeft.stableState;
}

bool Twang_DB9Joystick::getRawRight()
{
	return _inRight.stableState;
}

bool Twang_DB9Joystick::getRawUp()
{
	return _inUp.stableState;
}

bool Twang_DB9Joystick::getRawDown()
{
	return _inDown.stableState;
}

bool Twang_DB9Joystick::getRawFire()
{
	return _inFire.stableState;
}

#endif
