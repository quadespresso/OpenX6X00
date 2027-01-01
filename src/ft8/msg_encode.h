/*
 *  SPDX-License-Identifier: LGPL-2.1-or-later
 *
 *  Xiegu X6100 LVGL GUI - FT8/FT4 message text for any callsign
 *
 *  Copyright (c) 2026 Krzysztof Myszkowski SP2KMO
 *  Part of OpenX6100 (github.com/OpenX6100), from its d10ae10
 */

#pragma once

#include <stdbool.h>

#include <ft8lib/message.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FTX_CALL_MAX 11     /* plain text in a type 4 message */

/* A single callsign that can be sent in full, including a compound call. */
bool ftx_call_valid(const char *call);

/* A call FT8/FT4 packs in 28 bits: a base call, with /P or /R at most. It goes with a grid or a report in one
 * message. Any other (KF0QGT/6Y, PA/ON6URE, ON6URE/MM, OT4ABCD) goes as plain text only in a "type 4" message, which
 * holds one more call (as a hash) and RRR, RR73 or 73, but no grid and no report; elsewhere it goes as a hash */
bool ftx_call_is_standard(const char *call);

/* ftx_message_encode(), and the type 4 form WSJT-X sends for a non-standard call of ours, "<W1ABC> KF0QGT/6Y" and
 * "<W1ABC> KF0QGT/6Y RR73": ft8_lib takes it only with the hashed call without its brackets. One call and a report or
 * an end ("26AT101 -07", "26AT101 RR73": two CB calls in WSJT-CB) goes as free text, and free text right-aligned, as
 * WSJT-X packs them. The message is zeroed first */
ftx_message_rc_t ftx_encode_text(ftx_message_t *msg, ftx_callsign_hash_interface_t *hash_if, const char *text);

/* Free text the operator typed: out is it upper-cased, without spaces before or after. True when that is 1 to 13 of
 * A-Z 0-9 + - . / ? and space, and goes out as free text (not as a message of another type, "CQ A1AAA") */
/* Free text the operator typed: trimmed, upper-cased into out, and why it cannot go. CALLS: it names stations (two
 * calls, or CQ, DE or QRZ and a call), a standard message rather than free text */
typedef enum {
    FTX_FREE_TEXT_OK,
    FTX_FREE_TEXT_EMPTY,
    FTX_FREE_TEXT_LONG,    /* over 13 characters */
    FTX_FREE_TEXT_CHARS,   /* a character FT8 cannot carry */
    FTX_FREE_TEXT_CALLS,
} ftx_free_text_rc_t;

ftx_free_text_rc_t ftx_free_text_check(const char *in, char out[14]);

/* The words name stations, as ftx_free_text_check's CALLS: two calls, or CQ, DE or QRZ and a call */
bool ftx_text_names_stations(const char *text);

/* ftx_free_text_check's OK */
bool ftx_free_text_normalize(const char *in, char out[14]);

/* Text packed as free text whatever its words, as WSJT-X sends typed free text: ftx_encode_text would take "HNY JIM"
 * for two hashed calls ("<...> <...>") */
ftx_message_rc_t ftx_encode_free_text(ftx_message_t *msg, const char *text);

#ifdef __cplusplus
}
#endif
