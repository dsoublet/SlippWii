/* slippi_online/so_padpoll.h
 * The controller ports polled about once a millisecond (config.ini pad_poll_1ms=1); see so_padpoll.c.
 */
#ifndef SO_PADPOLL_H
#define SO_PADPOLL_H

/* From the kernel's main loop. Does nothing unless config.ini has pad_poll_1ms=1. */
void so_padpoll_tick(void);

#endif
