// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL

#include <keyboardmouseinput.h>

#include <QCoreApplication>
#include <QKeyEvent>
#include <QKeySequence>

#include <algorithm>
#include <cmath>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

// Mouse speed in counts per ms that fully deflects the stick at sensitivity 1.
// About 6 inches per second with an 800 DPI mouse
#define MOUSE_FULL_DEFLECTION_SPEED 5.0f
#define SLOW_WALK_DEFLECTION 0.5f
#define WHEEL_TAP_DOWN_MS 50.0f
#define WHEEL_TAP_UP_MS 34.0f
// Limits how long a fast spin keeps tapping after the wheel has stopped
#define WHEEL_TAPS_MAX 3
#define STICK_MAX 32767.0f

static const struct { int input; const char *id; const char *name; } named_inputs[] = {
	{ KeyboardMouseInput::MouseButton(Qt::LeftButton), "Mouse:Left", QT_TRANSLATE_NOOP("KeyboardMouseInput", "Mouse Left") },
	{ KeyboardMouseInput::MouseButton(Qt::RightButton), "Mouse:Right", QT_TRANSLATE_NOOP("KeyboardMouseInput", "Mouse Right") },
	{ KeyboardMouseInput::MouseButton(Qt::MiddleButton), "Mouse:Middle", QT_TRANSLATE_NOOP("KeyboardMouseInput", "Mouse Middle") },
	{ KeyboardMouseInput::MouseButton(Qt::BackButton), "Mouse:Back", QT_TRANSLATE_NOOP("KeyboardMouseInput", "Mouse Back") },
	{ KeyboardMouseInput::MouseButton(Qt::ForwardButton), "Mouse:Forward", QT_TRANSLATE_NOOP("KeyboardMouseInput", "Mouse Forward") },
	{ KeyboardMouseInput::WHEEL_UP, "Wheel:Up", QT_TRANSLATE_NOOP("KeyboardMouseInput", "Wheel Up") },
	{ KeyboardMouseInput::WHEEL_DOWN, "Wheel:Down", QT_TRANSLATE_NOOP("KeyboardMouseInput", "Wheel Down") },
	{ KeyboardMouseInput::UNBOUND, "None", QT_TRANSLATE_NOOP("KeyboardMouseInput", "None") },
	// QKeySequence has no reliable text for keys that are modifiers or locks
	{ Qt::Key_Shift, "Key:Shift", QT_TRANSLATE_NOOP("KeyboardMouseInput", "Shift") },
	{ Qt::Key_Control, "Key:Control", QT_TRANSLATE_NOOP("KeyboardMouseInput", "Ctrl") },
	{ Qt::Key_Alt, "Key:Alt", QT_TRANSLATE_NOOP("KeyboardMouseInput", "Alt") },
	{ Qt::Key_AltGr, "Key:AltGr", QT_TRANSLATE_NOOP("KeyboardMouseInput", "Alt Gr") },
	{ Qt::Key_Meta, "Key:Meta", QT_TRANSLATE_NOOP("KeyboardMouseInput", "Meta") },
	{ Qt::Key_CapsLock, "Key:CapsLock", QT_TRANSLATE_NOOP("KeyboardMouseInput", "Caps Lock") },
};

int KeyboardMouseInput::InputFromKeyEvent(const QKeyEvent *event)
{
	// Shift+Tab is reported as another key
	if(event->key() == Qt::Key_Backtab)
		return Qt::Key_Tab;
#ifdef Q_OS_WIN
	// Qt reports the character including Shift, so sprinting with Shift would turn "1" into "!".
	// Ask Windows for the unshifted character of the key instead
	const UINT vk = event->nativeVirtualKey();
	if(vk && !(vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9))
	{
		const UINT character = MapVirtualKeyW(vk, MAPVK_VK_TO_CHAR);
		// The top bit marks dead keys, which have their own Qt::Key
		if(character > 0x20 && character <= 0xffff)
			return QChar(static_cast<char16_t>(character)).toUpper().unicode();
	}
#endif
	return event->key();
}

QString KeyboardMouseInput::InputToString(int input)
{
	for(const auto &named : named_inputs)
	{
		if(named.input == input)
			return QString::fromLatin1(named.id);
	}
	if(!(input & (MOUSE_BUTTON_FLAG | WHEEL_FLAG)))
	{
		const QString text = QKeySequence(input).toString(QKeySequence::PortableText);
		const QKeySequence parsed(text, QKeySequence::PortableText);
		if(parsed.count() == 1 && parsed[0].toCombined() == input)
			return text;
	}
	return QStringLiteral("0x%1").arg(input, 0, 16);
}

int KeyboardMouseInput::InputFromString(const QString &text)
{
	for(const auto &named : named_inputs)
	{
		if(text == QLatin1String(named.id))
			return named.input;
	}
	if(text.size() > 2 && text.startsWith(QLatin1String("0x")))
	{
		bool ok = false;
		const int input = text.mid(2).toInt(&ok, 16);
		return ok ? input : -1;
	}
	const QKeySequence sequence(text, QKeySequence::PortableText);
	if(sequence.count() < 1 || sequence[0].key() == Qt::Key_unknown || !sequence[0].key())
		return -1;
	return sequence[0].key();
}

QString KeyboardMouseInput::InputDisplayName(int input)
{
	for(const auto &named : named_inputs)
	{
		if(named.input == input)
			return QCoreApplication::translate("KeyboardMouseInput", named.name);
	}
	if(input & MOUSE_BUTTON_FLAG)
	{
		int number = 1;
		for(int bit = (input & ~MOUSE_BUTTON_FLAG) >> 1; bit; bit >>= 1)
			number++;
		return QCoreApplication::translate("KeyboardMouseInput", "Mouse %1").arg(number);
	}
	const QString text = QKeySequence(input).toString(QKeySequence::NativeText);
	return text.isEmpty() ? InputToString(input) : text;
}

void KeyboardMouseInput::SetBindings(const QMultiMap<int, int> &input_to_action)
{
	Reset();
	bindings = input_to_action;
	bindings.remove(UNBOUND);
	// Without a key there would be no way to leave it
	const auto actions = bindings.values();
	if((vehicle_mode == VehicleMode::Driving && !actions.contains(static_cast<int>(ControllerButtonExt::DRIVING_MODE)))
		|| (vehicle_mode == VehicleMode::Flying && !actions.contains(static_cast<int>(ControllerButtonExt::FLYING_MODE))))
		vehicle_mode = VehicleMode::None;
}

bool KeyboardMouseInput::ActionHeld(int action) const
{
	for(const auto &actions : held)
	{
		if(actions.contains(action))
			return true;
	}
	return false;
}

int KeyboardMouseInput::VehicleAction(int action) const
{
	if(vehicle_mode == VehicleMode::None)
		return action;
	switch(action)
	{
		case static_cast<int>(ControllerButtonExt::ANALOG_STICK_LEFT_Y_UP): return CHIAKI_CONTROLLER_ANALOG_BUTTON_R2;
		case static_cast<int>(ControllerButtonExt::ANALOG_STICK_LEFT_Y_DOWN): return CHIAKI_CONTROLLER_ANALOG_BUTTON_L2;
	}
	if(vehicle_mode == VehicleMode::Driving)
		return action;
	switch(action)
	{
		case static_cast<int>(ControllerButtonExt::ANALOG_STICK_LEFT_X_UP): return CHIAKI_CONTROLLER_BUTTON_R1;
		case static_cast<int>(ControllerButtonExt::ANALOG_STICK_LEFT_X_DOWN): return CHIAKI_CONTROLLER_BUTTON_L1;
		case CHIAKI_CONTROLLER_BUTTON_DPAD_UP: return static_cast<int>(ControllerButtonExt::ANALOG_STICK_LEFT_Y_UP);
		case CHIAKI_CONTROLLER_BUTTON_DPAD_DOWN: return static_cast<int>(ControllerButtonExt::ANALOG_STICK_LEFT_Y_DOWN);
		case CHIAKI_CONTROLLER_BUTTON_DPAD_LEFT: return static_cast<int>(ControllerButtonExt::ANALOG_STICK_LEFT_X_DOWN);
		case CHIAKI_CONTROLLER_BUTTON_DPAD_RIGHT: return static_cast<int>(ControllerButtonExt::ANALOG_STICK_LEFT_X_UP);
		case static_cast<int>(ControllerButtonExt::ANALOG_STICK_RIGHT_Y_UP): return CHIAKI_CONTROLLER_BUTTON_DPAD_UP;
		case static_cast<int>(ControllerButtonExt::ANALOG_STICK_RIGHT_Y_DOWN): return CHIAKI_CONTROLLER_BUTTON_DPAD_DOWN;
		case static_cast<int>(ControllerButtonExt::ANALOG_STICK_RIGHT_X_DOWN): return CHIAKI_CONTROLLER_BUTTON_DPAD_LEFT;
		case static_cast<int>(ControllerButtonExt::ANALOG_STICK_RIGHT_X_UP): return CHIAKI_CONTROLLER_BUTTON_DPAD_RIGHT;
		default: return action;
	}
}

bool KeyboardMouseInput::Press(int input)
{
	if(held.contains(input))
		return false;

	QList<int> actions;
	// While the mouse is the finger on the touchpad, its left button presses the touchpad
	if(input == MouseButton(Qt::LeftButton) && ActionHeld(static_cast<int>(ControllerButtonExt::MOUSE_TO_TOUCHPAD)))
		actions = { CHIAKI_CONTROLLER_BUTTON_TOUCHPAD };
	else
		actions = bindings.values(input);
	if(actions.isEmpty())
		return false;

	held.insert(input, actions);
	auto toggle = [&](ControllerButtonExt action, VehicleMode mode) {
		if(actions.contains(static_cast<int>(action)))
			vehicle_mode = vehicle_mode == mode ? VehicleMode::None : mode;
	};
	toggle(ControllerButtonExt::DRIVING_MODE, VehicleMode::Driving);
	toggle(ControllerButtonExt::FLYING_MODE, VehicleMode::Flying);
	HeldChanged();
	return true;
}

bool KeyboardMouseInput::Release(int input)
{
	if(!held.remove(input))
		return false;
	HeldChanged();
	return true;
}

void KeyboardMouseInput::WheelNotch(int input)
{
	if(!IsBound(input))
		return;
	WheelTap &tap = wheel_taps[input];
	tap.pending = std::min(tap.pending + 1, WHEEL_TAPS_MAX);
}

void KeyboardMouseInput::AddMouseMotion(float dx, float dy)
{
	if(touch_id >= 0)
	{
		touch_x = std::clamp(touch_x + dx, 0.0f, touchpad_width);
		touch_y = std::clamp(touch_y + dy, 0.0f, touchpad_height);
		chiaki_controller_state_set_touch_pos(&touch_state, static_cast<uint8_t>(touch_id),
			static_cast<uint16_t>(touch_x), static_cast<uint16_t>(touch_y));
		return;
	}
	motion_x += dx;
	motion_y += dy;
}

void KeyboardMouseInput::Reset()
{
	held.clear();
	wheel_taps.clear();
	ClearMouseMotion();
	HeldChanged();
}

void KeyboardMouseInput::HeldChanged()
{
	// L2 is the brake in a vehicle
	aiming = vehicle_mode == VehicleMode::None && ActionHeld(CHIAKI_CONTROLLER_ANALOG_BUTTON_L2);
	UpdateTouch();
}

void KeyboardMouseInput::ClearMouseMotion()
{
	motion_x = motion_y = 0.0f;
	motion_history.clear();
	carry_x = carry_y = 0.0f;
	mouse_stick_x = mouse_stick_y = 0.0f;
}

void KeyboardMouseInput::UpdateTouch()
{
	const bool touching = ActionHeld(static_cast<int>(ControllerButtonExt::MOUSE_TO_TOUCHPAD));
	if(touching && touch_id < 0)
	{
		// Start in the middle so there is room to swipe in every direction
		touch_x = touchpad_width / 2.0f;
		touch_y = touchpad_height / 2.0f;
		touch_id = chiaki_controller_state_start_touch(&touch_state, static_cast<uint16_t>(touch_x), static_cast<uint16_t>(touch_y));
		// The camera shouldn't keep turning from movement before the touch
		ClearMouseMotion();
	}
	else if(!touching && touch_id >= 0)
	{
		chiaki_controller_state_stop_touch(&touch_state, static_cast<uint8_t>(touch_id));
		touch_id = -1;
	}
}

void KeyboardMouseInput::UpdateMouseStick(float dt_ms)
{
	const MouseConfig &config = aiming ? aim_config : mouse_config;
	// Average the speed over a short window. Idle ticks count too, so the total deflection over
	// time, and with it how far the camera turns, doesn't depend on the smoothing
	motion_history.append({ motion_x, motion_y, dt_ms });
	motion_x = motion_y = 0.0f;
	float sum_x = 0.0f, sum_y = 0.0f, sum_ms = 0.0f;
	for(const auto &sample : std::as_const(motion_history))
	{
		sum_x += sample.dx;
		sum_y += sample.dy;
		sum_ms += sample.dt_ms;
	}
	while(motion_history.size() > 1 && sum_ms - motion_history.first().dt_ms >= config.smoothing_ms)
	{
		const MotionSample oldest = motion_history.takeFirst();
		sum_x -= oldest.dx;
		sum_y -= oldest.dy;
		sum_ms -= oldest.dt_ms;
	}

	// The window isn't full yet right after a reset, which must not count the first movement twice
	const float window_ms = std::max({ sum_ms, config.smoothing_ms, 1.0f });
	const float scale = config.sensitivity / (MOUSE_FULL_DEFLECTION_SPEED * window_ms);
	float x = sum_x * scale;
	float y = sum_y * scale * config.vertical_ratio * (config.invert_y ? -1.0f : 1.0f);

	// A stick can't turn faster than fully tilted. Keep what a fast movement asked for beyond that
	// and pay it back afterwards, otherwise fast swipes would hardly turn further than slow ones.
	// Moving the mouse back cancels it, so the camera never keeps going against the hand
	if(x * carry_x + y * carry_y < 0.0f)
		carry_x = carry_y = 0.0f;
	// What is left of a swipe from before aiming is limited to what aiming allows
	const float carried_ms = std::hypot(carry_x, carry_y);
	if(carried_ms > config.carry_ms)
	{
		carry_x *= config.carry_ms / carried_ms;
		carry_y *= config.carry_ms / carried_ms;
	}
	x += carry_x / dt_ms;
	y += carry_y / dt_ms;
	const float wanted = std::hypot(x, y);
	carry_x = carry_y = 0.0f;
	if(wanted > 1.0f)
	{
		const float owed_ms = std::min((wanted - 1.0f) * dt_ms, config.carry_ms);
		carry_x = x / wanted * owed_ms;
		carry_y = y / wanted * owed_ms;
	}
	const float speed = wanted;
	if(speed < 0.0005f)
	{
		mouse_stick_x = mouse_stick_y = 0.0f;
		return;
	}
	// Shape only the length so the direction of the movement is kept
	const float curved = std::min(std::pow(speed, config.exponent), 1.0f);
	const float deflection = config.anti_deadzone + (1.0f - config.anti_deadzone) * curved;
	mouse_stick_x = x / speed * deflection;
	mouse_stick_y = y / speed * deflection;
}

bool KeyboardMouseInput::Tick(float dt_ms)
{
	const float prev_x = mouse_stick_x, prev_y = mouse_stick_y;
	if(touch_id < 0)
		UpdateMouseStick(dt_ms);
	bool changed = touch_id >= 0 || mouse_stick_x != prev_x || mouse_stick_y != prev_y;

	const auto inputs = wheel_taps.keys();
	for(int input : inputs)
	{
		WheelTap &tap = wheel_taps[input];
		tap.remaining_ms -= dt_ms;
		if(tap.remaining_ms > 0.0f)
			continue;
		if(tap.down)
		{
			changed |= Release(input);
			tap.down = false;
			tap.remaining_ms = WHEEL_TAP_UP_MS;
		}
		else if(tap.pending > 0)
		{
			changed |= Press(input);
			tap.pending--;
			tap.down = true;
			tap.remaining_ms = WHEEL_TAP_DOWN_MS;
		}
		else
			wheel_taps.remove(input);
	}
	return changed;
}

ChiakiControllerState KeyboardMouseInput::GetState() const
{
	ChiakiControllerState state = touch_state;
	bool left_xp = false, left_xn = false, left_yp = false, left_yn = false;
	bool right_xp = false, right_xn = false, right_yp = false, right_yn = false;
	bool slow_walk = false;

	for(const auto &actions : held)
	{
		for(int held_action : actions)
		{
			const int action = VehicleAction(held_action);
			switch(action)
			{
				case CHIAKI_CONTROLLER_ANALOG_BUTTON_L2: state.l2_state = 0xff; break;
				case CHIAKI_CONTROLLER_ANALOG_BUTTON_R2: state.r2_state = 0xff; break;
				case static_cast<int>(ControllerButtonExt::ANALOG_STICK_LEFT_X_UP): left_xp = true; break;
				case static_cast<int>(ControllerButtonExt::ANALOG_STICK_LEFT_X_DOWN): left_xn = true; break;
				// Y_UP is up on the stick, which is negative
				case static_cast<int>(ControllerButtonExt::ANALOG_STICK_LEFT_Y_UP): left_yn = true; break;
				case static_cast<int>(ControllerButtonExt::ANALOG_STICK_LEFT_Y_DOWN): left_yp = true; break;
				case static_cast<int>(ControllerButtonExt::ANALOG_STICK_RIGHT_X_UP): right_xp = true; break;
				case static_cast<int>(ControllerButtonExt::ANALOG_STICK_RIGHT_X_DOWN): right_xn = true; break;
				case static_cast<int>(ControllerButtonExt::ANALOG_STICK_RIGHT_Y_UP): right_yn = true; break;
				case static_cast<int>(ControllerButtonExt::ANALOG_STICK_RIGHT_Y_DOWN): right_yp = true; break;
				case static_cast<int>(ControllerButtonExt::SLOW_WALK): slow_walk = true; break;
				default:
					if(action > 0 && action < (1 << CHIAKI_CONTROLLER_BUTTONS_COUNT))
						state.buttons |= action;
					break;
			}
		}
	}

	// A real stick moves in a circle, so diagonals must not be longer than straight directions
	auto direction = [](bool xp, bool xn, bool yp, bool yn) {
		std::pair<float, float> v(float(xp) - float(xn), float(yp) - float(yn));
		if(v.first != 0.0f && v.second != 0.0f)
		{
			v.first *= float(M_SQRT1_2);
			v.second *= float(M_SQRT1_2);
		}
		return v;
	};
	auto left = direction(left_xp, left_xn, left_yp, left_yn);
	const float left_scale = STICK_MAX * (slow_walk ? SLOW_WALK_DEFLECTION : 1.0f);
	state.left_x = static_cast<int16_t>(std::lround(left.first * left_scale));
	state.left_y = static_cast<int16_t>(std::lround(left.second * left_scale));

	auto right = direction(right_xp, right_xn, right_yp, right_yn);
	if(right.first == 0.0f && right.second == 0.0f)
		right = { mouse_stick_x, mouse_stick_y };
	state.right_x = static_cast<int16_t>(std::lround(right.first * STICK_MAX));
	state.right_y = static_cast<int16_t>(std::lround(right.second * STICK_MAX));
	return state;
}
