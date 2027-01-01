# FT8/FT4 free text: tie it to the QSO, and reply

## Intent

After a QSO's 73 a station sent "HNY JIM": FT8 free text, no callsign in it. On the
radio it was dropped under Show: CQ and shown as anonymous grey traffic under Show:
All, so the operator could not tell who sent it and had no way to answer. WSJT-X
shows such a message in its Rx Frequency pane (near your partner's offset) and lets
you send any 13 characters from its Tx5 box. Bring both to the FT8 app.

## Goals

- A free text decode that is probably from a recent QSO partner is shown as such,
  under Show: CQ too: "G4ABC? HNY JIM".
- The operator can send a free text message: by pressing such a row, or at any time.

## Non-goals

- Callsign/name lookup (QRZ XML, HamQTH): separate idea.
- A saved list of texts (WSJT-X's Tx5 dropdown), the browser panel: later, on top of this.
- Auto never sends free text by itself.

## Anti-goals

- Free text attributed to a station with certainty it does not have: the "?" stays.
- A free text that spots, maps or logs a station (it names none).
- The radio transmitting free text repeatedly or without an explicit OK.

## Approaches

1. **Press the tied row, hold Force QSO save for any time (picked).** Reuses the
   text box and the TX path; no new setting; closest to WSJT-X.
2. Saved list of texts edited in the web configurator: more UI and a setting.
3. Free text field in the browser panel as well: webserver and JS tests too.

The operator picked 1; 2 and 3 can build on it.

## Design

**Receive (src/ft8/qso.cpp, qso.h).** A decode that parses as free text (no call
found) is tested against the QSO partners the processor holds: current, next, set
aside, plus a new short list of ended partners (QSO logged or dropped), each with its
last offset, slot parity and the time of its last message to us.

An ended partner leaves the list when any of these happen:

- it is decoded sending anything not to us (a CQ, a call or report to another
  station), in either parity: it has moved on;
- 5 minutes pass since its last decoded message to us;
- band, dial frequency or mode change, or the app closes.

Its repeated RR73 or 73 to us keeps it and restarts the 5 minutes; a free text
attributed to it does not (inferred, so a stranger cannot chain it alive).

A partner matches a free text when both hold:

- the decode came in that station's slot parity;
- the decode's offset is within `FREE_TEXT_HZ` (25 Hz) of that station's last offset.

Exactly one match: it is the likely sender, `meta.call_de` set, `meta.free_text =
true`, and a new `meta.likely = true` (the sender is inferred). None, or more than
one: no sender, the row as today. Generalises the CB `cb_sender()` idea to any call;
CB behaviour unchanged.

**Show (src/ft8_window.c, decode list, tiles).** A likely-sender row is a message to
you (red, shown under Show: CQ), its text "G4ABC? HNY JIM". The tiles and the lane
are left alone: a logged station turning red again ("calls you") would invite a new
QSO, and the free text has no report for its tag (planning call). No PSK Reporter spot, no map, no Auto Sync vote (as CB
free text today). Unmatched free text: as now.

**Send.** Press on a likely-sender row, or hold **Force QSO save** (page 2; it has
no hold today): the text box opens, label "Text: ", empty the first time with the
placeholder "e.g. TNX 73 GL" (not sent), then prefilled with the last free text sent
this session. OK on an empty box sends nothing. On OK: upper-cased, checked against
the FT8 free-text character set and 13 characters (refused with a message, nothing
sent, otherwise); queued once (repeats 1) in our next slot at the TX offset, TX Call
armed, a blue TX row as any TX. Encoded with the existing `msg_encode.c` free-text
path (right-aligned as WSJT-X).

**Refused** (a message on screen, nothing queued): while sending, in Hound, in FT2,
while a CQ/AA CQ/Gatherer run is active, with no callsign set. A queued QSO message
is replaced, as pressing another row replaces it.

## Builder's calls

- Once not repeated, FT2 excluded, queued QSO message replaced: my calls, agreed.
- Attribution and prefill: revised with the operator (ended partners dropped once
  seen moving on, else after 5 min; parity, offset, one match; empty box,
  placeholder only).
- Known gap: a partner that moves on without our decoding it stays up to 5 min;
  parity, offset and the one-match rule guard it.
- Exact row colour/tag in each theme follows "a message to you".
- Tests: extend the qso host tests (tools/ft8_*) for attribution (near/far offset,
  dropped on CQ or call to another, kept on repeated
  RR73, 5 min expiry, attributed free text not refreshing, wrong parity, two partners
  matching, CB unchanged) and the character check.
- MANUAL.md FT8 section: a paragraph for both halves.
