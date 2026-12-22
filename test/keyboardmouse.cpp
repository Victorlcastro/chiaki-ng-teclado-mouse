// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL

#include <munit.h>

#include <keyboardmouseinput.h>

#include <QKeyEvent>

#include <cmath>

static constexpr int LEFT_UP = static_cast<int>(ControllerButtonExt::ANALOG_STICK_LEFT_Y_UP);
static constexpr int LEFT_DOWN = static_cast<int>(ControllerButtonExt::ANALOG_STICK_LEFT_Y_DOWN);
static constexpr int LEFT_RIGHT = static_cast<int>(ControllerButtonExt::ANALOG_STICK_LEFT_X_UP);
static constexpr int RIGHT_LEFT = static_cast<int>(ControllerButtonExt::ANALOG_STICK_RIGHT_X_DOWN);
static constexpr int TOUCH = static_cast<int>(ControllerButtonExt::MOUSE_TO_TOUCHPAD);
static constexpr int WALK = static_cast<int>(ControllerButtonExt::SLOW_WALK);
static constexpr int MOUSE_LEFT = KeyboardMouseInput::MouseButton(Qt::LeftButton);
static constexpr float TICK = 8.0f;

static KeyboardMouseInput make_input()
{
	KeyboardMouseInput input;
	input.SetBindings({
		{ Qt::Key_W, LEFT_UP }, { Qt::Key_S, LEFT_DOWN }, { Qt::Key_D, LEFT_RIGHT }, { Qt::Key_J, RIGHT_LEFT },
		{ Qt::Key_Space, CHIAKI_CONTROLLER_BUTTON_CROSS }, { Qt::Key_Return, CHIAKI_CONTROLLER_BUTTON_CROSS },
		{ Qt::Key_X, CHIAKI_CONTROLLER_BUTTON_L3 }, { Qt::Key_X, CHIAKI_CONTROLLER_BUTTON_R3 },
		{ MOUSE_LEFT, CHIAKI_CONTROLLER_ANALOG_BUTTON_R2 },
		{ KeyboardMouseInput::WHEEL_UP, CHIAKI_CONTROLLER_BUTTON_PYRAMID },
		{ Qt::Key_G, TOUCH }, { Qt::Key_CapsLock, WALK },
	});
	return input;
}

static MunitResult test_opposite_keys(const MunitParameter[], void *)
{
	auto input = make_input();
	input.Press(Qt::Key_W);
	munit_assert_int(input.GetState().left_y, ==, -32767);
	input.Press(Qt::Key_S);
	munit_assert_int(input.GetState().left_y, ==, 0);
	// Releasing one of them must not stop the other
	input.Release(Qt::Key_W);
	munit_assert_int(input.GetState().left_y, ==, 32767);
	input.Release(Qt::Key_S);
	munit_assert_int(input.GetState().left_y, ==, 0);
	return MUNIT_OK;
}

static MunitResult test_diagonal_and_walk(const MunitParameter[], void *)
{
	auto input = make_input();
	input.Press(Qt::Key_W);
	input.Press(Qt::Key_D);
	auto state = input.GetState();
	munit_assert_double_equal(std::hypot(state.left_x, state.left_y) / 32767.0, 1.0, 3);
	input.Press(Qt::Key_CapsLock);
	state = input.GetState();
	munit_assert_double_equal(std::hypot(state.left_x, state.left_y) / 32767.0, 0.5, 3);
	return MUNIT_OK;
}

static MunitResult test_buttons(const MunitParameter[], void *)
{
	auto input = make_input();
	munit_assert_false(input.Press(Qt::Key_P));
	munit_assert_false(input.Release(Qt::Key_P));
	// Two keys on one button
	input.Press(Qt::Key_Space);
	input.Press(Qt::Key_Return);
	input.Release(Qt::Key_Space);
	munit_assert_uint32(input.GetState().buttons, ==, CHIAKI_CONTROLLER_BUTTON_CROSS);
	input.Release(Qt::Key_Return);
	munit_assert_uint32(input.GetState().buttons, ==, 0);
	// One key on two buttons
	input.Press(Qt::Key_X);
	munit_assert_uint32(input.GetState().buttons, ==, CHIAKI_CONTROLLER_BUTTON_L3 | CHIAKI_CONTROLLER_BUTTON_R3);
	input.Press(MOUSE_LEFT);
	munit_assert_uint8(input.GetState().r2_state, ==, 0xff);
	input.Reset();
	ChiakiControllerState idle, state = input.GetState();
	chiaki_controller_state_set_idle(&idle);
	munit_assert_true(chiaki_controller_state_equals(&idle, &state));
	return MUNIT_OK;
}

static MunitResult test_mouse_direction_and_stop(const MunitParameter[], void *)
{
	auto input = make_input();
	KeyboardMouseInput::MouseConfig config;
	config.exponent = 1.0f;
	input.SetMouseConfig(config);
	for(int i = 0; i < 10; i++)
	{
		input.AddMouseMotion(12, -16);
		input.Tick(TICK);
	}
	auto state = input.GetState();
	munit_assert_int(state.right_x, >, 0);
	munit_assert_int(state.right_y, <, 0);
	munit_assert_double_equal(double(-state.right_y) / state.right_x, 16.0 / 12.0, 2);
	// 20 counts in 8 ms is 2.5 per ms of 5 for full deflection, on top of the deadzone
	munit_assert_double_equal(std::hypot(state.right_x, state.right_y) / 32767.0, 0.15 + 0.85 * 0.5, 2);

	for(int i = 0; i < 4; i++)
		input.Tick(TICK);
	state = input.GetState();
	munit_assert_int(state.right_x, ==, 0);
	munit_assert_int(state.right_y, ==, 0);
	munit_assert_false(input.Tick(TICK));

	// Never beyond the circle
	input.AddMouseMotion(5000, 5000);
	input.Tick(TICK);
	state = input.GetState();
	munit_assert_double(std::hypot(state.right_x, state.right_y), <=, 32768.0);

	// A key for the same stick wins
	input.Press(Qt::Key_J);
	munit_assert_int(input.GetState().right_x, ==, -32767);
	munit_assert_int(input.GetState().right_y, ==, 0);
	return MUNIT_OK;
}

static double total_deflection(float smoothing_ms, float dt_ms)
{
	auto input = make_input();
	KeyboardMouseInput::MouseConfig config;
	config.smoothing_ms = smoothing_ms;
	config.anti_deadzone = 0.0f;
	config.exponent = 1.0f;
	input.SetMouseConfig(config);
	double total = 0;
	for(float t = 0; t < 1000; t += dt_ms)
	{
		if(t >= 200 && t < 600)
			input.AddMouseMotion(4 * dt_ms, 0);
		input.Tick(dt_ms);
		total += input.GetState().right_x / 32767.0 * dt_ms;
	}
	return total;
}

static MunitResult test_mouse_distance_kept(const MunitParameter[], void *)
{
	// The camera turns equally far regardless of smoothing and timer jitter
	const double expected = 400.0 * 4.0 / 5.0;
	for(float smoothing : { 0.0f, 24.0f, 100.0f })
	{
		for(float dt : { 4.0f, 8.0f, 16.0f })
			munit_assert_double(std::fabs(total_deflection(smoothing, dt) - expected), <, 1.0);
	}
	return MUNIT_OK;
}

static MunitResult test_mouse_config(const MunitParameter[], void *)
{
	auto input = make_input();
	KeyboardMouseInput::MouseConfig config;
	config.anti_deadzone = 0.0f;
	config.invert_y = true;
	config.vertical_ratio = 0.5f;
	config.sensitivity = 2.0f;
	config.smoothing_ms = 0.0f;
	config.exponent = 1.0f;
	input.SetMouseConfig(config);
	input.AddMouseMotion(10, 10);
	input.Tick(TICK);
	const auto state = input.GetState();
	munit_assert_double_equal(state.right_x / 32767.0, 0.5, 3);
	munit_assert_double_equal(state.right_y / 32767.0, -0.25, 3);
	return MUNIT_OK;
}

static double flick_deflection(float carry_ms, bool reverse)
{
	auto input = make_input();
	KeyboardMouseInput::MouseConfig config;
	config.carry_ms = carry_ms;
	input.SetMouseConfig(config);
	double total = 0;
	for(int i = 0; i < 100; i++)
	{
		// 1600 counts at once, worth 320 ms of full deflection
		if(i < 2)
			input.AddMouseMotion(800, 0);
		else if(reverse && i == 6)
			input.AddMouseMotion(-8, 0);
		input.Tick(TICK);
		const int x = input.GetState().right_x;
		if(reverse && i == 6)
			munit_assert_int(x, <, 0);
		total += x / 32767.0 * TICK;
	}
	return total;
}

static MunitResult test_mouse_flick(const MunitParameter[], void *)
{
	munit_assert_double(flick_deflection(0, false), <, 40);
	const double limited = flick_deflection(150, false);
	munit_assert_double(limited, >, 150);
	munit_assert_double(limited, <, 200);
	// With enough time to catch up nothing is lost
	munit_assert_double(std::fabs(flick_deflection(500, false) - 320), <, 2);
	// Moving back stops it at once
	munit_assert_double(flick_deflection(500, true), <, 60);
	return MUNIT_OK;
}

static MunitResult test_mouse_aim(const MunitParameter[], void *)
{
	auto input = make_input();
	input.SetBindings({ { Qt::Key_Q, CHIAKI_CONTROLLER_ANALOG_BUTTON_L2 }, { Qt::Key_E, CHIAKI_CONTROLLER_ANALOG_BUTTON_L2 } });
	KeyboardMouseInput::MouseConfig config;
	config.anti_deadzone = 0.0f;
	config.exponent = 1.0f;
	config.smoothing_ms = 0.0f;
	config.carry_ms = 500.0f;
	input.SetMouseConfig(config);
	config.sensitivity = 0.5f;
	config.carry_ms = 16.0f;
	input.SetAimConfig(config);
	auto deflection = [&](float dx) {
		input.AddMouseMotion(dx, 0);
		input.Tick(TICK);
		return input.GetState().right_x / 32767.0;
	};
	munit_assert_double_equal(deflection(20), 0.5, 3);
	input.Press(Qt::Key_Q);
	input.Press(Qt::Key_E);
	munit_assert_double_equal(deflection(20), 0.25, 3);
	input.Release(Qt::Key_Q);
	munit_assert_double_equal(deflection(20), 0.25, 3);
	input.Release(Qt::Key_E);
	munit_assert_double_equal(deflection(20), 0.5, 3);

	// A swipe right before aiming must not drag the crosshair along
	deflection(5000);
	munit_assert_double_equal(deflection(0), 1.0, 3);
	input.Press(Qt::Key_Q);
	int ticks = 0;
	while(deflection(0) > 0)
		munit_assert_int(++ticks, <=, 2);
	return MUNIT_OK;
}

static MunitResult test_driving(const MunitParameter[], void *)
{
	static constexpr int DRIVING = static_cast<int>(ControllerButtonExt::DRIVING_MODE);
	const QMultiMap<int, int> bindings = { { Qt::Key_W, LEFT_UP }, { Qt::Key_S, LEFT_DOWN }, { Qt::Key_D, LEFT_RIGHT }, { Qt::Key_V, DRIVING } };
	auto input = make_input();
	input.SetBindings(bindings);
	// Also applies to a key that is already held
	input.Press(Qt::Key_W);
	input.Press(Qt::Key_V);
	input.Release(Qt::Key_V);
	munit_assert_true(input.GetVehicleMode() == KeyboardMouseInput::VehicleMode::Driving);
	input.Press(Qt::Key_D);
	auto state = input.GetState();
	munit_assert_uint8(state.r2_state, ==, 0xff);
	munit_assert_uint8(state.l2_state, ==, 0);
	munit_assert_int(state.left_x, ==, 32767);
	munit_assert_int(state.left_y, ==, 0);
	input.Release(Qt::Key_W);
	input.Press(Qt::Key_S);
	state = input.GetState();
	munit_assert_uint8(state.r2_state, ==, 0);
	munit_assert_uint8(state.l2_state, ==, 0xff);
	// Opening the menu releases the keys but doesn't leave the car
	input.Reset();
	munit_assert_true(input.GetVehicleMode() == KeyboardMouseInput::VehicleMode::Driving);
	munit_assert_uint8(input.GetState().l2_state, ==, 0);
	input.Press(Qt::Key_V);
	munit_assert_true(input.GetVehicleMode() == KeyboardMouseInput::VehicleMode::None);
	input.Press(Qt::Key_W);
	state = input.GetState();
	munit_assert_uint8(state.r2_state, ==, 0);
	munit_assert_int(state.left_y, ==, -32767);
	return MUNIT_OK;
}

static MunitResult test_flying(const MunitParameter[], void *)
{
	KeyboardMouseInput input;
	input.SetBindings({
		{ Qt::Key_W, LEFT_UP }, { Qt::Key_S, LEFT_DOWN }, { Qt::Key_D, LEFT_RIGHT }, { Qt::Key_J, RIGHT_LEFT },
		{ Qt::Key_Up, CHIAKI_CONTROLLER_BUTTON_DPAD_UP }, { Qt::Key_Left, CHIAKI_CONTROLLER_BUTTON_DPAD_LEFT },
		{ Qt::Key_V, static_cast<int>(ControllerButtonExt::DRIVING_MODE) },
		{ Qt::Key_X, static_cast<int>(ControllerButtonExt::FLYING_MODE) },
	});
	// Straight from the car to the helicopter
	input.Press(Qt::Key_V);
	input.Release(Qt::Key_V);
	input.Press(Qt::Key_X);
	input.Release(Qt::Key_X);
	munit_assert_true(input.GetVehicleMode() == KeyboardMouseInput::VehicleMode::Flying);
	for(int key : { Qt::Key_W, Qt::Key_D, Qt::Key_Up, Qt::Key_Left })
		input.Press(key);
	auto state = input.GetState();
	munit_assert_uint8(state.r2_state, ==, 0xff);
	munit_assert_uint8(state.l2_state, ==, 0);
	munit_assert_uint32(state.buttons, ==, CHIAKI_CONTROLLER_BUTTON_R1);
	munit_assert_int(state.left_x, <, -20000);
	munit_assert_int(state.left_y, <, -20000);
	input.Reset();
	input.Press(Qt::Key_J);
	state = input.GetState();
	munit_assert_uint32(state.buttons, ==, CHIAKI_CONTROLLER_BUTTON_DPAD_LEFT);
	munit_assert_int(state.right_x, ==, 0);
	input.Reset();
	input.Press(Qt::Key_X);
	munit_assert_true(input.GetVehicleMode() == KeyboardMouseInput::VehicleMode::None);
	input.Press(Qt::Key_Up);
	munit_assert_uint32(input.GetState().buttons, ==, CHIAKI_CONTROLLER_BUTTON_DPAD_UP);
	return MUNIT_OK;
}

static MunitResult test_touchpad(const MunitParameter[], void *)
{
	auto input = make_input();
	input.SetTouchpadSize(1919, 1079);
	input.Press(Qt::Key_G);
	auto state = input.GetState();
	munit_assert_int8(state.touches[0].id, >=, 0);
	munit_assert_uint16(state.touches[0].x, ==, 959);
	input.AddMouseMotion(-5000, 100);
	input.Tick(TICK);
	state = input.GetState();
	munit_assert_uint16(state.touches[0].x, ==, 0);
	munit_assert_uint16(state.touches[0].y, ==, 639);
	munit_assert_int(state.right_x, ==, 0);
	// Click presses the touchpad instead of R2, also when released after the touch
	input.Press(MOUSE_LEFT);
	state = input.GetState();
	munit_assert_uint32(state.buttons, ==, CHIAKI_CONTROLLER_BUTTON_TOUCHPAD);
	munit_assert_uint8(state.r2_state, ==, 0);
	input.Release(Qt::Key_G);
	munit_assert_int8(input.GetState().touches[0].id, ==, -1);
	input.Release(MOUSE_LEFT);
	munit_assert_uint32(input.GetState().buttons, ==, 0);
	return MUNIT_OK;
}

static MunitResult test_wheel(const MunitParameter[], void *)
{
	auto input = make_input();
	input.WheelNotch(KeyboardMouseInput::WHEEL_DOWN);
	munit_assert_false(input.HasPendingWheel());
	for(int i = 0; i < 10; i++)
		input.WheelNotch(KeyboardMouseInput::WHEEL_UP);
	int presses = 0;
	bool down = false;
	for(int i = 0; i < 200 && input.HasPendingWheel(); i++)
	{
		input.Tick(TICK);
		const bool now = input.GetState().buttons & CHIAKI_CONTROLLER_BUTTON_PYRAMID;
		if(now && !down)
			presses++;
		down = now;
	}
	munit_assert_int(presses, ==, 3);
	munit_assert_false(down);
	munit_assert_false(input.HasPendingWheel());
	return MUNIT_OK;
}

static MunitResult test_text(const MunitParameter[], void *)
{
	const int inputs[] = {
		KeyboardMouseInput::UNBOUND, KeyboardMouseInput::WHEEL_UP, KeyboardMouseInput::WHEEL_DOWN, MOUSE_LEFT,
		KeyboardMouseInput::MouseButton(Qt::ExtraButton5), Qt::Key_A, Qt::Key_1, Qt::Key_Space, Qt::Key_Tab,
		Qt::Key_Escape, Qt::Key_Return, Qt::Key_Enter, Qt::Key_Shift, Qt::Key_Control, Qt::Key_Alt, Qt::Key_CapsLock,
		Qt::Key_F5, Qt::Key_Home, Qt::Key_Comma, Qt::Key_Plus, Qt::Key_Backslash, Qt::Key_Ccedilla, Qt::Key_Dead_Tilde,
		Qt::Key_Dead_Acute,
	};
	for(int input : inputs)
	{
		const QString text = KeyboardMouseInput::InputToString(input);
		munit_assert_int(KeyboardMouseInput::InputFromString(text), ==, input);
		munit_assert_false(KeyboardMouseInput::InputDisplayName(input).isEmpty());
	}
	// Written by versions that only knew keys
	munit_assert_int(KeyboardMouseInput::InputFromString("Backspace"), ==, Qt::Key_Backspace);
	munit_assert_int(KeyboardMouseInput::InputFromString(""), ==, -1);
	munit_assert_int(KeyboardMouseInput::InputFromString("0xzz"), ==, -1);
	return MUNIT_OK;
}

static MunitResult test_key_event(const MunitParameter[], void *)
{
	QKeyEvent backtab(QEvent::KeyPress, Qt::Key_Backtab, Qt::ShiftModifier);
	munit_assert_int(KeyboardMouseInput::InputFromKeyEvent(&backtab), ==, Qt::Key_Tab);
#ifdef Q_OS_WIN
	// Letters are the same key with and without Shift in every layout
	QKeyEvent letter(QEvent::KeyPress, Qt::Key_W, Qt::ShiftModifier, 17, 'W', 0, "W");
	munit_assert_int(KeyboardMouseInput::InputFromKeyEvent(&letter), ==, Qt::Key_W);
	QKeyEvent plain(QEvent::KeyPress, Qt::Key_1, Qt::NoModifier, 2, '1', 0, "1");
	QKeyEvent shifted(QEvent::KeyPress, Qt::Key_Exclam, Qt::ShiftModifier, 2, '1', 0, "!");
	munit_assert_int(KeyboardMouseInput::InputFromKeyEvent(&shifted), ==, KeyboardMouseInput::InputFromKeyEvent(&plain));
	QKeyEvent space(QEvent::KeyPress, Qt::Key_Space, Qt::ShiftModifier, 57, 0x20, 0, " ");
	munit_assert_int(KeyboardMouseInput::InputFromKeyEvent(&space), ==, Qt::Key_Space);
#endif
	return MUNIT_OK;
}

#define TEST(name) { (char *)"/" #name, test_##name, nullptr, nullptr, MUNIT_TEST_OPTION_NONE, nullptr }
static MunitTest tests[] = {
	TEST(opposite_keys),
	TEST(diagonal_and_walk),
	TEST(buttons),
	TEST(mouse_direction_and_stop),
	TEST(mouse_distance_kept),
	TEST(mouse_config),
	TEST(mouse_flick),
	TEST(mouse_aim),
	TEST(driving),
	TEST(flying),
	TEST(touchpad),
	TEST(wheel),
	TEST(text),
	TEST(key_event),
	{ nullptr, nullptr, nullptr, nullptr, MUNIT_TEST_OPTION_NONE, nullptr }
};

int main(int argc, char *argv[])
{
	static const MunitSuite suite = { (char *)"/keyboardmouse", tests, nullptr, 1, MUNIT_SUITE_OPTION_NONE };
	return munit_suite_main(&suite, nullptr, argc, argv);
}
