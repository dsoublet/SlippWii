/* slippi_online/so_padpoll.c
 * Optional (config.ini pad_poll_1ms=1, off by default): the Wii's controller ports polled about
 * once a millisecond, as an "overclocked" 1000 Hz adapter does on a PC.
 *
 * The SI asks each controller for its state on a schedule of its own, the poll register (SIPOLL):
 * X video lines between polls, Y polls a field. Melee sets 131 lines, 2 a field (0x00830280 with a
 * controller in port 1: tools/rollback/rollback.c), so the answer a frame plays is about 7.8 ms old
 * at the retrace. Here the register is set to the SDK's own 1 ms setting (SISetSamplingRate(1):
 * 15 lines, 18 a field; the SDK doubles the lines in 480p, where a line is half as long), so the
 * answer is at most about a millisecond old when the game reads it.
 *
 * The game still reads the pad once a frame: this makes a press reach the game up to ~7 ms
 * sooner, it does not let the game see more presses. Online, the rollback engine reads the pad up
 * to 7 ms before the retrace while there are rollbacks (rollback.c, poll_early_track), and with
 * this the age of a press follows that read: from ~1 ms to ~8 ms, where Melee's setting keeps it
 * at 7.8 ms whatever the read's lead. Never older than without it.
 *
 * The SDK writes the register itself only when a port's polling is turned on or off (a controller
 * plugged in or out), with its own X and Y; the main loop looks once a millisecond and sets ours
 * again. The kernel reaches the SI's registers at 0x0D806400 (Patch.c's diagnostics read them).
 */
#include "global.h"
#include "so_padpoll.h"
#include "so_platform.h"
#include "so_client.h"

#define SI_POLL_HW	0x0D806430
#define POLL_X(v)	(((v) >> 16) & 0x3FF)
#define POLL_Y(v)	(((v) >> 8) & 0xFF)
#define POLL_XY_MASK	0x03FFFF00u
#define POLL_ENABLED	0xF0u		/* EN0-EN3: a port being polled */

#define FAST_X		15		/* lines between polls in 480i (the SDK's 1 ms: 15 x 63.6 us) */
#define FAST_Y		18		/* polls a field (the SDK's 1 ms) */
#define PROGRESSIVE_X	200		/* Melee's own X: 131 in 480i, 262 in 480p */
#define CHECK_TICKS	1899		/* HW_TIMER ticks (526.7 ns): about 1 ms */
#define LOG_MOST	8

static u32 last_check;
static u32 logged;

void so_padpoll_tick(void)
{
	const SoConfig *cfg;
	u32 v, x, want_x, want;

	if (TimerDiffTicks(last_check) < CHECK_TICKS)
		return;
	last_check = read32(HW_TIMER);
	cfg = so_client_config();
	if (!cfg || !cfg->pad_poll_1ms)
		return;
	v = read32(SI_POLL_HW);
	if (!(v & POLL_ENABLED))
		return;		/* no port polled yet: the game has not set the SI up, or no controller */
	x = POLL_X(v);
	if ((x == FAST_X || x == FAST_X * 2) && POLL_Y(v) == FAST_Y)
		return;		/* ours */
	want_x = x >= PROGRESSIVE_X ? FAST_X * 2 : FAST_X;
	want = (v & ~POLL_XY_MASK) | want_x << 16 | (u32)FAST_Y << 8;
	write32(SI_POLL_HW, want);
	if (logged < LOG_MOST) {
		logged++;
		so_log("padpoll: SI poll %08x -> %08x (%s; read back %08x)", (unsigned)v, (unsigned)want,
		       want_x == FAST_X ? "480i" : "480p", (unsigned)read32(SI_POLL_HW));
	}
}
