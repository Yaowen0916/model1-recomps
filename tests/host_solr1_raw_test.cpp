// SOL-R1 raw profile: pure-function checks (no device needed).
#include "../src/host/solr1_raw.h"
#include <cassert>
#include <cstdio>

int main()
{
	assert(solr1::name_is_solr1("Thrustmaster Sol-R [R] Flightstick"));
	assert(solr1::name_is_solr1("Thrustmaster Sol-R [R] Viper"));
	assert(solr1::name_is_solr1("Sol-R [R] Flightstick"));   // joy.cpl name
	assert(solr1::name_is_solr1("Thrustmaster Viper Flightstick"));
	assert(!solr1::name_is_solr1("Xbox 360 Controller"));
	assert(!solr1::name_is_solr1("Thrustmaster T300 Racing Wheel"));
	assert(!solr1::name_is_solr1(nullptr));
	assert(solr1::name_is_viper("Thrustmaster Sol-R [R] Viper"));
	assert(!solr1::name_is_viper("Thrustmaster Sol-R [R] Flightstick"));
	// joy.cpl numbering used directly: SDL index = joy.cpl - 1
	assert(solr1::BTN_TRIGGER1 == 23 && solr1::BTN_TRIGGER2 == 24);
	// base square buttons: Coin 5/7, Start 6/8 (joy.cpl - 1)
	assert(solr1::BTN_COIN_A == 4 && solr1::BTN_START_A == 5);
	assert(solr1::BTN_COIN_B == 6 && solr1::BTN_START_B == 7);
	// Wing War Smoke on Viper joy.cpl 28
	assert(solr1::BTN_SMOKE == 27);
	// deadzone: inside 4% -> 0, full deflection stays full, no smoothing state
	int x = 1000, y = 0;
	solr1::apply_deadzone(x, y);
	assert(x == 0 && y == 0);
	x = 32767; y = 0;
	solr1::apply_deadzone(x, y);
	assert(x > 32000 && y == 0);
	x = 16384; y = 0;
	solr1::apply_deadzone(x, y);
	assert(x > 14000 && x < 16384);   // rescaled, not clipped
	// throttle endpoints: bottom 1% -> 0, top 1% -> full, monotonic
	assert(solr1::throttle_norm(-32768) == 0);
	assert(solr1::throttle_norm(32767) == 32767);
	assert(solr1::throttle_norm(0) > 15000 && solr1::throttle_norm(0) < 17500);
	assert(solr1::throttle_norm(-16000) < solr1::throttle_norm(0));
	assert(solr1::throttle_norm(0) < solr1::throttle_norm(16000));
	printf("host_solr1_raw_test: PASS\n");
	return 0;
}
