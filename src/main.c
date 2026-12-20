/*
 * P29: test harness for a Hamming(7,4) parity encoder built from
 * discrete PNP-transistor XOR gates.
 *
 *   p1 = d1 ^ d2 ^ d4     p2 = d1 ^ d3 ^ d4     p3 = d2 ^ d3 ^ d4
 *
 * Shell (picocom -b 115200 /dev/ttyACM0):
 *   hamming test [bits]          all 16 data words; bits = which parities
 *                                are built, e.g. "1", "12", "123" (default)
 *   hamming set <d1> <d2> <d3> <d4>   hold one input, print parities + codeword
 */
#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/shell/shell.h>
#include <string.h>
#include <stdlib.h>

#define U DT_PATH(zephyr_user)

static const struct gpio_dt_spec d[4] = {
	GPIO_DT_SPEC_GET(U, d1_gpios), GPIO_DT_SPEC_GET(U, d2_gpios),
	GPIO_DT_SPEC_GET(U, d3_gpios), GPIO_DT_SPEC_GET(U, d4_gpios),
};
static const struct gpio_dt_spec p[3] = {
	GPIO_DT_SPEC_GET(U, p1_gpios), GPIO_DT_SPEC_GET(U, p2_gpios),
	GPIO_DT_SPEC_GET(U, p3_gpios),
};

/* Reference encoder in software: what the hardware must produce. */
static void parity_ref(const int dv[4], int pv[3])
{
	pv[0] = dv[0] ^ dv[1] ^ dv[3];
	pv[1] = dv[0] ^ dv[2] ^ dv[3];
	pv[2] = dv[1] ^ dv[2] ^ dv[3];
}

/* Drive d1..d4, let the transistor gates settle, read p1..p3. */
static void apply(const int dv[4], int pv[3])
{
	for (int i = 0; i < 4; i++) {
		gpio_pin_set_dt(&d[i], dv[i]);
	}
	k_busy_wait(200);  /* gate delays are ~us; 200 us is plenty */
	for (int i = 0; i < 3; i++) {
		pv[i] = gpio_pin_get_dt(&p[i]);
	}
}

static int cmd_test(const struct shell *sh, size_t argc, char **argv)
{
	const char *bits = (argc > 1) ? argv[1] : "123";
	bool use[3] = { strchr(bits, '1'), strchr(bits, '2'), strchr(bits, '3') };
	int fails = 0;

	shell_print(sh, "d1 d2 d3 d4 | p1 p2 p3 got | p1 p2 p3 exp |");
	shell_print(sh, "------------+-------------+-------------+------");
	for (int n = 0; n < 16; n++) {
		int dv[4] = { (n >> 3) & 1, (n >> 2) & 1, (n >> 1) & 1, n & 1 };
		int got[3], exp[3];
		char g[3], e[3];
		bool ok = true;

		apply(dv, got);
		parity_ref(dv, exp);
		for (int i = 0; i < 3; i++) {
			g[i] = use[i] ? '0' + got[i] : '-';
			e[i] = use[i] ? '0' + exp[i] : '-';
			if (use[i] && got[i] != exp[i]) {
				ok = false;
			}
		}
		fails += !ok;
		shell_print(sh, " %d  %d  %d  %d |  %c  %c  %c    |  %c  %c  %c    | %s",
			    dv[0], dv[1], dv[2], dv[3], g[0], g[1], g[2],
			    e[0], e[1], e[2], ok ? "PASS" : "FAIL <--");
	}
	int zero[4] = { 0 }, dummy[3];
	apply(zero, dummy);
	shell_print(sh, "%s: %d/16 data words correct (checked parities: %s)",
		    fails ? "ENCODER FAULTY" : "ENCODER OK", 16 - fails, bits);
	return 0;
}

static int cmd_set(const struct shell *sh, size_t argc, char **argv)
{
	int dv[4], pv[3], ev[3];

	for (int i = 0; i < 4; i++) {
		dv[i] = atoi(argv[i + 1]) ? 1 : 0;
	}
	apply(dv, pv);
	parity_ref(dv, ev);
	shell_print(sh, "d = %d%d%d%d  ->  p1 p2 p3 = %d %d %d  (expected %d %d %d)",
		    dv[0], dv[1], dv[2], dv[3], pv[0], pv[1], pv[2], ev[0], ev[1], ev[2]);
	/* Hamming(7,4) codeword order: p1 p2 d1 p3 d2 d3 d4 */
	shell_print(sh, "codeword (p1 p2 d1 p3 d2 d3 d4) = %d%d%d%d%d%d%d",
		    pv[0], pv[1], dv[0], pv[2], dv[1], dv[2], dv[3]);
	shell_print(sh, "inputs held: measure the breadboard nodes now");
	return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(sub_ham,
	SHELL_CMD_ARG(test, NULL, "Test all 16 inputs: hamming test [1|12|123]", cmd_test, 1, 1),
	SHELL_CMD_ARG(set, NULL, "Hold inputs: hamming set <d1> <d2> <d3> <d4>", cmd_set, 5, 0),
	SHELL_SUBCMD_SET_END);
SHELL_CMD_REGISTER(hamming, &sub_ham, "Transistor Hamming(7,4) encoder tests", NULL);

int main(void)
{
	for (int i = 0; i < 4; i++) {
		gpio_pin_configure_dt(&d[i], GPIO_OUTPUT_INACTIVE);
	}
	for (int i = 0; i < 3; i++) {
		/* pull-down so unbuilt parity inputs read a stable 0 */
		gpio_pin_configure_dt(&p[i], GPIO_INPUT | GPIO_PULL_DOWN);
	}
	printk("P29 Hamming encoder harness ready. Try: hamming test 1\n");
	return 0;
}
