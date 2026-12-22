// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL

#ifndef CHIAKI_KEYBOARDMOUSEINPUT_H
#define CHIAKI_KEYBOARDMOUSEINPUT_H

#include <chiaki/controller.h>

#include <QList>
#include <QMap>
#include <QMultiMap>
#include <QString>

#include <utility>

class QKeyEvent;

enum class ControllerButtonExt
{
	// must not overlap with ChiakiControllerButton and ChiakiControllerAnalogButton
	ANALOG_STICK_LEFT_X_UP = (1 << 18),
	ANALOG_STICK_LEFT_X_DOWN = (1 << 19),
	ANALOG_STICK_LEFT_Y_UP = (1 << 20),
	ANALOG_STICK_LEFT_Y_DOWN = (1 << 21),
	ANALOG_STICK_RIGHT_X_UP = (1 << 22),
	ANALOG_STICK_RIGHT_X_DOWN = (1 << 23),
	ANALOG_STICK_RIGHT_Y_UP = (1 << 24),
	ANALOG_STICK_RIGHT_Y_DOWN = (1 << 25),
	ANALOG_STICK_LEFT_X = (1 << 26),
	ANALOG_STICK_LEFT_Y = (1 << 27),
	ANALOG_STICK_RIGHT_X = (1 << 28),
	ANALOG_STICK_RIGHT_Y = (1 << 29),
	MISC1 = (1 << 30),
	// Keyboard/mouse only actions. Unlike the ones above these are plain ids, not usable in a bitmask
	MOUSE_TO_TOUCHPAD = (1 << 30) | 1,
	SLOW_WALK = (1 << 30) | 2,
	DRIVING_MODE = (1 << 30) | 3,
	FLYING_MODE = (1 << 30) | 4,
};

/**
 * Turns keyboard and mouse input into a controller state.
 *
 * Keys, mouse buttons and wheel directions share one id space ("input"), and every input can be
 * bound to any number of controller actions. The state is always derived from the set of inputs
 * currently held, so opposite or overlapping keys can't leave a stick or button stuck.
 *
 * Holds no reference to the window or the session, and isn't thread safe.
 */
class KeyboardMouseInput
{
	public:
		// Keyboard keys use their Qt::Key value, which stays below these flags
		static constexpr int UNBOUND = 0;
		static constexpr int WHEEL_FLAG = 0x20000000;
		static constexpr int WHEEL_UP = WHEEL_FLAG | 1;
		static constexpr int WHEEL_DOWN = WHEEL_FLAG | 2;
		static constexpr int MOUSE_BUTTON_FLAG = 0x40000000;

		static constexpr int MouseButton(Qt::MouseButton button) { return MOUSE_BUTTON_FLAG | static_cast<int>(button); }

		/** Input for a key event, independent of Shift where the platform allows it ("1" instead of "!") */
		static int InputFromKeyEvent(const QKeyEvent *event);
		/** Stable text for the settings file */
		static QString InputToString(int input);
		/** @return the input, or -1 if the text is not valid */
		static int InputFromString(const QString &text);
		/** Text for the user */
		static QString InputDisplayName(int input);

		struct MouseConfig
		{
			float sensitivity = 1.0f;
			float vertical_ratio = 1.0f;	// vertical relative to horizontal sensitivity
			bool invert_y = false;
			float anti_deadzone = 0.15f;	// deflection of the slowest movement, to get past the game's deadzone
			// < 1 boosts slow movement, > 1 dampens it. Games usually turn disproportionately slowly
			// with a slightly tilted stick, so the default counters that
			float exponent = 0.6f;
			float smoothing_ms = 16.0f;
			// Movement faster than a fully tilted stick can turn is caught up on for this long
			float carry_ms = 150.0f;
		};

		void SetBindings(const QMultiMap<int, int> &input_to_action);
		void SetMouseConfig(const MouseConfig &config) { mouse_config = config; }
		/** Used instead while L2 is held, since aiming needs small and precise movements */
		void SetAimConfig(const MouseConfig &config) { aim_config = config; }
		void SetTouchpadSize(float width, float height) { touchpad_width = width; touchpad_height = height; }

		bool IsBound(int input) const { return bindings.contains(input); }

		/** @return whether the state may have changed */
		bool Press(int input);
		bool Release(int input);
		/** Taps the bound actions once, long enough for a game to notice */
		void WheelNotch(int input);
		/** Relative mouse movement in counts, y pointing down */
		void AddMouseMotion(float dx, float dy);
		/** Releases everything that is held and forgets pending movement */
		void Reset();

		/** Advances mouse movement and wheel taps. @return whether the state may have changed */
		bool Tick(float dt_ms);
		bool HasPendingWheel() const { return !wheel_taps.isEmpty(); }

		/**
		 * Toggled by the DRIVING_MODE and FLYING_MODE actions, stays on when everything is released.
		 *
		 * Both turn forward and backward of the left stick into R2 and L2, which accelerate and brake,
		 * or climb and descend, in most games. Flying also needs yaw and tilt at the same time, so left
		 * and right become L1 and R1, the D-pad keys tilt with the left stick, and the right stick keys
		 * take over the D-pad.
		 */
		enum class VehicleMode { None, Driving, Flying };
		VehicleMode GetVehicleMode() const { return vehicle_mode; }

		ChiakiControllerState GetState() const;

	private:
		struct MotionSample { float dx, dy, dt_ms; };
		struct WheelTap { int pending = 0; float remaining_ms = 0.0f; bool down = false; };

		QMultiMap<int, int> bindings;
		// Actions are resolved when the input goes down so its release always undoes the same ones
		QMap<int, QList<int>> held;
		QMap<int, WheelTap> wheel_taps;

		MouseConfig mouse_config, aim_config;
		bool aiming = false;
		VehicleMode vehicle_mode = VehicleMode::None;
		float motion_x = 0.0f, motion_y = 0.0f;
		QList<MotionSample> motion_history;
		// Movement still owed to the game, in ms of full deflection
		float carry_x = 0.0f, carry_y = 0.0f;
		float mouse_stick_x = 0.0f, mouse_stick_y = 0.0f;

		float touchpad_width = 1919.0f, touchpad_height = 1079.0f;
		int touch_id = -1;
		float touch_x = 0.0f, touch_y = 0.0f;
		ChiakiControllerState touch_state;

		bool ActionHeld(int action) const;
		int VehicleAction(int action) const;
		void ClearMouseMotion();
		void HeldChanged();
		void UpdateTouch();
		void UpdateMouseStick(float dt_ms);

	public:
		KeyboardMouseInput() { chiaki_controller_state_set_idle(&touch_state); }
};

#endif // CHIAKI_KEYBOARDMOUSEINPUT_H
