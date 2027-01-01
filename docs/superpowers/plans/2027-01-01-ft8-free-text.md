# FT8/FT4 Free Text Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Tie a free text decode ("HNY JIM") to the QSO partner who probably sent it, show it as a message to us, and let the operator send a free text message of their own.

**Architecture:** The QSO processor (`src/ft8/qso.cpp`) keeps a short list of ended partners and attributes free text by slot parity, offset and a single match; the caller passes the decode's parity in `ftx_msg_meta_t`. `msg_encode.c` gains a free-text normaliser. `ft8_window.c` shows attributed rows, opens the text box from a row press or a hold of Force QSO save, and queues the text once.

**Tech Stack:** C11 / C++17, LVGL 8, ft8_lib; host tests in `tools/ft8_qso` (processor, encoder), `tools/ft8_tiles` (heard list), `tools/ft8_focus` (the real FT8 window under a fixture).

**Spec:** `docs/superpowers/specs/2027-01-01-ft8-free-text-design.md`

## Global Constraints

- Attribution window: an ended partner is dropped once decoded sending anything not to us, or 5 minutes after its last decoded message to us, or at band/dial/mode change or app close (the processor is recreated by `decoder_restart()`).
- A match needs the decode in the partner's slot parity and within `FREE_TEXT_HZ` (25 Hz) of its last offset; exactly one match, else no sender.
- A repeated RR73/73 to us keeps the partner and restarts its 5 minutes; an attributed free text does not.
- QSOs in progress (current, next, aside) need only parity and offset.
- Row text: `"<CALL>? <free text>"`. No PSK Reporter spot, map entry or Auto Sync vote; tiles and lane unchanged.
- Free text: at most 13 characters after upper-casing, characters from ` 0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ+-./?`, not empty after trimming.
- Box label `"Text: "`, placeholder `"e.g. TNX 73 GL"` the first time, then prefilled with the last text sent this session.
- Sent once (`repeats = 1`), our next slot, at the TX offset, TX Call armed.
- Refused with an on-screen message: while sending, Hound on, FT2, a CQ/AA CQ/Gatherer run active, no callsign set. A queued QSO message is replaced.
- CB (WSJT-CB) free text behaviour unchanged.
- Code comments and MANUAL.md in the project's existing prose style.

## Review Focus

1. A stranger's free text at a set-aside partner's offset in the same parity, after the partner has CQ'd again: must get no sender. Test in Task 1 (`moved_on_partner_is_dropped`).
2. Two recent partners on nearby offsets (Gatherer, both within 25 Hz) and the same parity: no sender rather than a guess. Task 1 (`two_matches_no_sender`).
3. Free text that starts with our own call ("Q1QQQ TNX"): today it is type OTHER with `to_me` false; it must still attribute by offset/parity and not start a QSO on press. Task 1 (`own_call_free_text_attributes`) and Task 4 (press opens box, `tx_msg` unchanged until OK).
4. Lower-case or 14-character input, or characters like `!` or `,`, typed into the box: refused, box stays open, nothing queued. Task 2 (normaliser) and Task 4 (box).
5. Pressing the attributed row while a Gatherer run is active: refused, the run keeps going. Task 4 (`free_text_refused_during_run`).

---

### Task 1: Attribute free text to a QSO partner (processor)

**Files:**
- Modify: `src/ft8/qso.h` (meta fields, `Candidate` parity, processor partner list, C setter)
- Modify: `src/ft8/qso.cpp` (`add_rx_text`, `start_new_slot`, `clear`, new private helpers)
- Test: `tools/ft8_qso/qso_test.cpp` (new group `free_text()`, called from `main`)

**Interfaces:**
- Produces, in `ftx_msg_meta_t`:
  - `bool odd;` input, the decode's slot parity, set by the caller like `freq_hz`; `add_rx_text` must not reset it.
  - `bool likely;` output, reset to false by `add_rx_text`; true when `call_de` was inferred for free text. Then also `free_text = true`, `to_me = true`, `type = FXT_MSG_TYPE_OTHER`.
- Produces: `extern void ftx_qso_processor_set_partner_slots(FTxQsoProcessor *p, int slots);` slot ends an ended partner is kept after its last message to us; default 20 (5 min of FT8).
- Consumes: existing `Candidate::heard_near()`, `cb_pair()`, `start_new_slot()`.

- [ ] **Step 1: Write the failing tests** in a new `static void free_text(void)` in `qso_test.cpp`, using a new helper `rx_par(const char *text, int snr, float freq_hz, bool odd)` (like `rx_at`, also setting `meta.odd`). Scenarios, each after `begin(...)`, the partner worked to a logged QSO at 1200 Hz, odd parity (answer `CQ A1AAA IN80`, its report, our R-report, its `RR73`, our 73, all its decodes `odd = true`):
  - `attributes_after_73`: `rx_par("HNY JIM", -10, 1210, true)` gives `likely && free_text && to_me && !strcmp(call_de, "A1AAA") && type == FXT_MSG_TYPE_OTHER`; `tx.msg` unchanged; `logged.size() == 1`.
  - `wrong_parity`: the same at `odd = false` gives `!likely && !call_de[0]`.
  - `too_far`: at 1230 Hz gives `!likely`.
  - `moved_on_partner_is_dropped`: after `rx_par("CQ A1AAA IN80", -10, 1200, true)` (or `"B2BBB A1AAA -05"`), the free text gives `!likely`.
  - `repeat_rr73_keeps`: 19 slot ends, then `"Q1QQQ A1AAA RR73"` again, then 19 more slot ends: the free text still gives `likely`.
  - `expires`: 20 slot ends after its last message to us (with `set_partner_slots` default), the free text gives `!likely`; at 19 it gives `likely`.
  - `free_text_does_not_refresh`: free text at 10 and 18 slot ends attributes, then at 21 it does not.
  - `set_partner_slots`: with `ftx_qso_processor_set_partner_slots(qso, 40)` it still attributes at 39 slot ends.
  - `two_matches_no_sender`: a second partner B2BBB logged at 1215 Hz, odd; free text at 1208 Hz odd gives `!likely`.
  - `current_qso_partner`: mid-QSO (after A1AAA's report, before RR73) free text at 1205 Hz odd gives `likely` for A1AAA, and the QSO continues (the next `RR73` logs once).
  - `own_call_free_text_attributes`: `"Q1QQQ TNX"` at 1200 Hz odd after the 73 gives `likely`, `call_de` A1AAA.
  - `dropped_qso_partner`: A1AAA's report to us, then our R-report goes out its 6 retries with no answer (the QSO dropped, not logged); free text at 1200 Hz odd within 20 slot ends of its report gives `likely`.
  - `cb_unchanged`: rerun the existing `cb_calls()` group unchanged (it must still pass).
- [ ] **Step 2: Run, expect failures** (`odd` and `likely` undefined, compile error).
  Run: `host/build.sh` once if `build-host/deps` is missing, then `make -C tools/ft8_qso`
  Expected: build fails on `meta.likely`.
- [ ] **Step 3: Implement.**
  - `Candidate`: store `_odd` (set with `_freq_hz` when its station's message carries a known offset: extend `set_msg_type(type, freq_hz, odd)`), and `bool heard_near(float freq_hz, bool odd)` requiring both.
  - Processor: `struct Partner { std::string call; float freq_hz; bool odd; int slots; };` `std::vector<Partner> _partners;` `int _partner_slots = 20;`.
    - A partner is added or refreshed (slots = 0, offset/parity updated) at every parsed decode to us with a `call_de` (grid, report, R-report, RR73, 73), at the end of `add_rx_text`. So a QSO logged or dropped alike stays a partner after its candidate goes; a duplicate of a live candidate is harmless (distinct calls are counted). Never from attributed free text.
    - Any parsed decode with `call_de` of a partner and `!to_me` erases that partner (at the end of `add_rx_text`, once `meta` is filled).
    - `start_new_slot()`: `++slots`; erase at `slots >= _partner_slots`. `clear()` empties the list.
    - Attribution: at the end of `add_rx_text`, when `meta->type == FXT_MSG_TYPE_OTHER && !meta->call_de[0] && !meta->free_text`, collect the distinct calls matching among `_cur_candidate`, `_next_candidate`, `_aside` (parity + offset) and `_partners` (parity + offset). Exactly one: fill `call_de`, set `likely`, `free_text`, `to_me`. Also cover the early `return` for an unknown-hash message: it must not be attributed (it has a call, just unknown).
  - C wrapper `ftx_qso_processor_set_partner_slots`.
- [ ] **Step 4: Run, expect pass.**
  Run: `make -C tools/ft8_qso`
  Expected: `FT8 QSO OK: N of N cases`.
- [ ] **Step 5: Commit.**
  ```bash
  git add src/ft8/qso.h src/ft8/qso.cpp tools/ft8_qso/qso_test.cpp
  git commit -m "FT8/FT4: tie a free text decode to the QSO partner who probably sent it"
  ```

### Task 2: Free text normaliser

**Files:**
- Modify: `src/ft8/msg_encode.h`, `src/ft8/msg_encode.c`
- Test: `tools/ft8_qso/qso_test.cpp` (new group `free_text_input()`)

**Interfaces:**
- Produces: `bool ftx_free_text_normalize(const char *in, char out[14]);` upper-cases, trims leading/trailing spaces, collapses nothing else; true when the result is 1 to 13 characters, all from the FT8 free text set, and `ftx_encode_text()` packs it as `FTX_MESSAGE_TYPE_FREE_TEXT`. `out` is undefined on false.

- [ ] **Step 1: Failing tests:** true and out equal for `"tnx 73 gl"` → `"TNX 73 GL"`, `" HNY 73 "` → `"HNY 73"`, `"1234567890ABC"` (13). False for `""`, `"   "`, `"1234567890ABCD"` (14), `"HNY!"`, `"73, GL"`. For `"TNX 73 GL"`: `ftx_encode_text` then `ftx_message_decode` gives back `"TNX 73 GL"`.
- [ ] **Step 2: Run, expect link failure.** `make -C tools/ft8_qso`
- [ ] **Step 3: Implement** in `msg_encode.c` beside `encode_free()`. A text that `ftx_encode_text` packs as a standard message (e.g. `"CQ A1AAA"`) is refused: the operator asked for free text, not a directed message.
- [ ] **Step 4: Run, expect pass.** `make -C tools/ft8_qso`
- [ ] **Step 5: Commit.**
  ```bash
  git add src/ft8/msg_encode.h src/ft8/msg_encode.c tools/ft8_qso/qso_test.cpp
  git commit -m "FT8: check and upper-case a free text message before it is queued"
  ```

### Task 3: Show the attributed row (window, heard list)

**Files:**
- Modify: `src/ft8_window.c` (`add_rx_text` ~2570-2660, `decoder_start` ~1077)
- Modify: `src/ft8/heard.c` (`ft8_heard_add`)
- Test: `tools/ft8_tiles/ft8_tiles_test.c`, `tools/ft8_focus/ft8_focus_test.c` (new `free_text_rows()` in `__wrap_main`)

**Interfaces:**
- Consumes: Task 1's `meta.odd`, `meta.likely`, `ftx_qso_processor_set_partner_slots`.

- [ ] **Step 1: Failing tests.**
  - `ft8_tiles_test.c`: `ft8_heard_add` of a `CELL_RX_TO_ME` cell with `meta.likely = true` for a call already heard and logged leaves its `called`, `logged` and `cd.meta.type` as they were; for an unheard call it adds nothing.
  - `ft8_focus_test.c` `free_text_rows()`: open FT8 with `cfg_ft8_show_all = 0`; work DL1ABC at 1200 Hz to RR73 through `add_rx_text` with odd slots as `replies()` does; then `add_rx_text(-9, "HNY JIM", &rx_odd, 1205, 0)`; `step()`. The last row posted is `CELL_RX_TO_ME`, `meta.likely`, text ending in `"DL1ABC? HNY JIM"`, flag of DL1ABC's country. Then `"HNY ALL"` at 1600 Hz: no row (Show: CQ drops it, as today).
- [ ] **Step 2: Run, expect failures.** `make -C tools/ft8_tiles` and `make -C tools/ft8_focus`
- [ ] **Step 3: Implement.**
  - `add_rx_text`: set `meta.odd = odd` in the initialiser. `row.cell_type = CELL_RX_TO_ME` already follows `to_me`. For `meta.likely`: text `"%s %s? %s"` (slot time, call, decode), and `set_country(&row, meta.call_de)` although `parsed` is false. `parsed` stays false for it (type OTHER), so no spot, map or Auto Sync: keep it that way.
  - `decoder_start`: `ftx_qso_processor_set_partner_slots(p, (int)(300.0f / ftx_slot_time(cur_proto()) + 0.5f));` (20 FT8, 40 FT4).
  - `heard.c`: `ft8_heard_add` returns early for `cd->meta.likely`.
- [ ] **Step 4: Run, expect pass.** Both `make` targets; also `make -C tools/ft8_qso`.
- [ ] **Step 5: Commit.**
  ```bash
  git add src/ft8_window.c src/ft8/heard.c tools/ft8_tiles/ft8_tiles_test.c tools/ft8_focus/ft8_focus_test.c
  git commit -m "FT8/FT4: show a partner's free text as a message to us, its sender marked as likely"
  ```

### Task 4: Send a free text message (window)

**Files:**
- Modify: `src/ft8_window.c` (`answer_row` ~2370, `button_force`, new `free_text_open()`, `free_text_typed()`)
- Modify: `docs/MANUAL.md` (FT8 section after the Auto/Gatherer bullets ~4580, and the page table row 2: "Force QSO save (hold for Free text)")
- Test: `tools/ft8_focus/ft8_focus_test.c` (new `free_text_send()` in `__wrap_main`)

**Interfaces:**
- Consumes: Task 2's `ftx_free_text_normalize`, Task 3's attributed rows.
- Produces (file-static in `ft8_window.c`): `static void free_text_open(void);` `static bool free_text_typed(void);` `static char free_text_last[14];` (session only, cleared nowhere else), and `static bool free_text_queue(const char *text, const char **why);`: every refusal check and the queueing, no UI; on false `*why` is the message to show. The text box calls it; a browser command (the planned right-click menu) will call it too.

- [ ] **Step 1: Failing tests** in `free_text_send()`, pattern of `typed_call()`:
  - Press the attributed row from Task 3's setup (`list_pressed(&row)` with `meta.likely`): `kb_open`, placeholder `"e.g. TNX 73 GL"`, text empty, `tx_msg` unchanged, no QSO started (`ftx_qso_processor_exchange_call(qso)` unchanged).
  - Bad input `"tnx!"`, `"1234567890ABCD"`, `""`: READY keeps `kb_open`, `!tx_msg.msg[0]`.
  - `"tnx 73 gl"` READY: `!kb_open`, `tx_msg.msg == "TNX 73 GL"`, `repeats == 1`, `tx_enabled`, `tx_odd` the next slot from now (`first_tx_slot_odd()`), TX offset unchanged; `transmit()` in that slot reaches the player once and encodes as `FTX_MESSAGE_TYPE_FREE_TEXT`.
  - Hold Force QSO save on page 2: box opens prefilled `"TNX 73 GL"`.
  - `free_text_refused_during_run`: with Gatherer running (as `gather_controls()` starts it), the row press and the hold show a message and open no box; `gatherer == GATHER_RUNNING` after.
  - Refused also: `sending = true`; `hound_cb(NULL)` on; FT2 (`mode_cb` to FT2); `params.callsign.x[0] = 0`.
  - A queued QSO message (`"DL1ABC ON6URE R-09"`) is replaced by the free text on OK.
- [ ] **Step 2: Run, expect failures.** `make -C tools/ft8_focus`
- [ ] **Step 3: Implement.**
  - `answer_row`: before the Hound branch, `if (cd->meta.likely) { free_text_open(); return false; }`.
  - `button_force`: `.hold = force_hold_cb` calling `free_text_open()`; `force_hold_cb` ignores the press when `kb_open`.
  - `free_text_open()`: the refusals of the Global Constraints, each with its own `msg_schedule_text_fmt` (reuse "Not while sending", "Call sign required"; new: "Free text: not in Hound", "Free text: FT8 and FT4 only", "Free text: stop the run first"); then `textarea_window_open_w_label(free_text_typed, kb_cancel_cb, "Text: ")`, accepted chars the free text set plus lower case, max length 13, placeholder or `free_text_last`, `kb_open = true`, list removed from the group as `tx_call_hold_cb` does.
  - `free_text_queue()`: `ftx_free_text_normalize` or "Free text: up to 13 of A-Z 0-9 + - . / ? and space"; under `qso_lock()` the refusals (`sending`, run, Hound, FT2, no callsign); `tx_msg` = text, `repeats = 1`, `tx_odd = first_tx_slot_odd()`, `first_reply = false`, `tx_gen++`; store `free_text_last`; `kb_close()`, `subject_i_set(cq_enabled, false)`, `subject_i_set(tx_enabled, true)`. `free_text_typed()`: `free_text_queue()`; false: show `why`, box stays open; true: `kb_close()`, `msg_schedule_text_fmt("Next TX: %s", text)`. `free_text_open()` runs the same refusals up front (shared helper) so a refused box never opens.
  - MANUAL.md: a **Free text** bullet covering the "CALL?" row and its rules in one short paragraph, and how to send (row press, hold Force QSO save, 13 characters, once).
- [ ] **Step 4: Run, expect pass.** `make -C tools/ft8_focus`, then `make -C tools/ft8_qso`, `make -C tools/ft8_tiles`, `make -C tools/ft8_cb`.
- [ ] **Step 5: Commit.**
  ```bash
  git add src/ft8_window.c docs/MANUAL.md tools/ft8_focus/ft8_focus_test.c
  git commit -m "FT8/FT4: send a free text message from a partner's row or a hold of Force QSO save"
  ```

### Task 5: Full build and radio checklist

**Files:**
- Modify: `TODO.md` (a "free text, on a radio" entry)

- [ ] **Step 1: Cross build.** Run the project's firmware build per `docs/DEVELOPING.md` for one radio. Expected: no new warnings in `src/ft8*`.
- [ ] **Step 2: TODO entry** with the checks only a radio can do: a real "73"-then-free-text from a partner on 20 m FT8 and FT4; a free text sent and seen in WSJT-X on another station as `TNX 73 GL`; the row in each theme (RF.Guru, 1bit, Outdoor); the browser panel list showing the row (unchanged code path, check only).
- [ ] **Step 3: Commit.**
  ```bash
  git add TODO.md
  git commit -m "TODO: FT8 free text checks on a radio"
  ```
