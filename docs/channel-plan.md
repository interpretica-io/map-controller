# Channel Planning: ACS and Background CAC

map-controller can pick the operating channel and bandwidth of every radio in
the EasyMesh network (Automatic Channel Selection, ACS), and can clear DFS
channels in the background so that ACS can move onto them without an outage
(background CAC, `preclear_dfs`). This document describes how both work, when
they act, how a channel is chosen, and how to configure, monitor and
troubleshoot them.

---

## Contents

1. [Concepts](#1-concepts)
2. [Architecture](#2-architecture)
3. [When ACS runs](#3-when-acs-runs)
4. [The ACS cycle](#4-the-acs-cycle)
5. [How a channel is chosen](#5-how-a-channel-is-chosen)
6. [How the agent scores channels](#6-how-the-agent-scores-channels)
7. [Multi-hop networks](#7-multi-hop-networks)
8. [DFS handling and background CAC](#8-dfs-handling-and-background-cac)
9. [Configuration](#9-configuration)
10. [ubus interface](#10-ubus-interface)
11. [Status values](#11-status-values)
12. [Logging and troubleshooting](#12-logging-and-troubleshooting)
13. [Design properties and limitations](#13-design-properties-and-limitations)

---

## 1. Concepts

| Term | Meaning |
|---|---|
| **Opclass** | IEEE operating class. It fixes the band and bandwidth: for example 115 = 5 GHz 20 MHz ch36–48, 128 = 5 GHz 80 MHz, 129 = 5 GHz 160 MHz. |
| **Channel (in an 80/160 MHz opclass)** | The **centre** channel of the block: 42/58/106/… for 80 MHz, 50/114 for 160 MHz. |
| **Control channel** | The primary 20 MHz channel inside a wider block. |
| **Preference** | A score from 0 to 15 per opclass/channel. 0 = not operable, 15 = most preferred. Each agent reports its own in the *Channel Preference Report*. |
| **Reason** | The low nibble that goes with a preference: unspecified (non-DFS), DFS usable (CAC needed), DFS available (CAC passed), DFS NOP (radar, non-occupancy period), regulatory disallowed, … |
| **CAC** | Channel Availability Check: the radar listen period required before transmitting on a DFS channel. |
| **Background CAC** | A CAC run while the radio keeps serving on its current channel (MIMO-reduced, dedicated radio or time-sliced), so the channel is cleared without an outage. |
| **bSTA** | The backhaul station interface a repeater uses to connect to its parent. |

---

## 2. Architecture

ACS is split between the agent and the controller:

```
 Agent (each node)                                  Controller
 ─────────────────                                  ──────────
 driver survey / scan                              ┌─────────────────────────┐
        │                                          │ when to re-evaluate     │
        ▼                                          │  (metrics, timers,      │
 libwifi scoring  ── score 0..100 + DFS state      │   schedule, CAC, ubus)  │
        │                                          ├─────────────────────────┤
        ▼                                          │ merge downstream chain  │
 map-agent  ── preference 0..15 + reason ────────► │ filter + rank           │
                Channel Preference Report          │ keep or switch          │
                                                   │ pick bw + ctrl channel  │
 hostapd chan_switch (CSA)  ◄───────────────────── └─────────────────────────┘
                Channel Selection Request
```

- **The agent decides how good each channel is.** The controller does not
  compute channel quality and does not read scan results when choosing a
  channel.
- **The controller decides when to change, and to what.** It combines the
  preferences of all radios that must share the channel, applies policy
  (DFS, CAC, channel lists), and sends a Channel Selection Request.
- The agent performs the switch with a CSA. Repeaters connected over Wi-Fi
  follow their parent's CSA through their bSTA.

Because the controller plans channels centrally, nodes do not need to run
their own local ACS: they can start quickly on a non-DFS channel and let the
controller optimise afterwards.

EasyMesh messages used:

| Purpose | CMDU |
|---|---|
| Fresh survey | Channel Scan Request / Report |
| Fresh scores | Channel Preference Query / Report (+ CAC Status Report TLV on 5 GHz) |
| Switch | Channel Selection Request / Response |
| Confirmation | Operating Channel Report |
| Trigger input | AP Metrics Response (Radio Metrics TLV) |
| Background CAC | CAC Request / CAC Termination |
| CAC result | CAC Completion Report, CAC Status Report |

---

## 3. When ACS runs

ACS is **event driven**. Nothing runs unless one of the triggers below
fires.

| Trigger | Default | Condition | Scope |
|---|---|---|---|
| **Metrics** | on | The current channel got noticeably worse (§3.1) | one radio |
| **Periodic** (`acs_timeout`) | off | Every N seconds | all radios, staggered |
| **Schedule** (`acs_time`) | off | At configured times of day | all radios, staggered |
| **CAC completed** | on with `preclear_dfs` | A background CAC requested by the controller succeeded (§8.2) | one radio |
| **Radar** | on, also with `acs 0` | The agent's Channel Preference Report puts a 5 GHz channel into non-occupancy that was not in it before (§8.1) | the radio, or its backhaul parent |
| **Manual** (`trigger_acs`) | — | Operator ubus call | selected agent/band |

When `acs_time` is set, the metrics trigger and `acs_timeout` are
**suppressed**: ACS then runs only on schedule (and on manual, CAC or
radar triggers).

For a staggered run (periodic or schedule), radio timers are armed at 10 s,
70 s, 130 s, … so that no two radios scan or switch at the same time.

### 3.1 Metrics trigger

Each agent reports radio metrics every `report_metric_periodic` seconds
(node policy, default 5 s). For each radio the controller tracks:

| Metric | Source (Radio Metrics TLV) | Scale |
|---|---|---|
| OBSS busy | ReceiveOther | 0–255 = 0–100 % airtime used by other BSSs |
| Noise | Noise (ANPI) | 0.5 dB steps, 0 = -110 dBm |
| tx / rx | Transmit / ReceiveSelf | 0–255 airtime |

Processing:

1. Every sample updates an EWMA (`0.6 × new + 0.4 × previous`).
2. Every **300 s** the EWMA is stored as a snapshot and compared with the
   previous snapshot.
3. A rise is noted when, on the **same channel and bandwidth**:
   - OBSS busy rose by **more than 30** (≈ 12 % airtime), or
   - noise rose by **more than 20 ANPI units** (= 10 dB).
4. The recalculation is requested only when the next snapshot, 300 s
   later, still shows the rise against the same baseline. A rise that is
   gone by then was a burst; it is logged and dropped.
5. An OBSS rise is ignored when the mesh's own radios on the same channel
   raised their own airtime by at least half of it over the same two
   snapshots: a repeater's clients are "other BSS" traffic for the parent,
   and the repeater follows a channel change, so moving would not help.
6. A channel or bandwidth change resets the history. The first comparison
   after a switch is skipped.

This is a **step-change detector on the current channel**. It reacts to
interference that lasts at least two snapshots (5 to 10 min), not to a
short burst such as a download on a neighbouring BSS. It does not react to
a channel that is steadily busy, and it does not notice that another
channel has become better. Use `acs_timeout` or `acs_time` for regular
reassessment.

A recalculation from this trigger is also more conservative than the
others: it skips DFS channels that still need a CAC, and it
keeps the current channel unless the best candidate is at least **2
preference steps** better (§5).

---

## 4. The ACS cycle

```
trigger
  │
  ▼
radio ACS timer ──► backoff?            → stop
                ──► bSTA link? (§7.2)   → stop  "skipped - bsta connected"
                ──► recalc pending?     → stop
                │
                ├─ acs_scan_before_recalc = 1 (default)
                │      Channel Scan Request (short or full)   "scan requested"
                │      Channel Scan Report                    "scan done"
                │
                ▼
          Channel Preference Query
          Channel Preference Report (+ CAC status)
                │
                ▼
          channel decision (§5)        → "current_best" | "best_selected"
                │
                ▼
          Channel Selection Request    → "best_requested"
          Channel Selection Response   → "best_accepted" | "best_rejected" | "backoff"
          Operating Channel Report     → "best_set" | "best_set timeout"
```

### 4.1 Short and full scan

When the radio is carrying traffic (any tx/rx in its metrics), the
controller asks for a **short scan** to limit off-channel time. On a live
network this is the usual case. Otherwise it asks for a **full scan** of
every 20 MHz channel the radio supports.

| Band | Opclass | Short scan channels |
|---|---|---|
| 2.4 GHz | 81 | 1, 6, 11 |
| 5 GHz lower | 115 | 36 |
| 5 GHz DFS | 118 | 52 |
| 5 GHz DFS upper | 121 | 100, 116 |
| 5 GHz upper | 124 | 149 |
| 6 GHz | 131 | PSC channels 5, 21, 37, 53, 69, 85, 101, 117, 133, 149, 165, 181, 197 |

On 5 GHz this samples one 20 MHz channel per 80 MHz block.

With `acs_scan_before_recalc 0`, the scan is skipped and the agent scores
channels from whatever survey data it already has.

---

## 5. How a channel is chosen

The decision runs per radio once the fresh Channel Preference Report
arrives.

### Step 1: Target bandwidth

| Band | Target |
|---|---|
| **5 GHz** | Always the **widest bandwidth usable without a CAC**: the widest opclass with a channel that is non-DFS or DFS-available. When `acs_prevent_cac 0` and the radio supports background CAC, DFS-usable channels also count. |
| 2.4 / 6 GHz | The highest supported bandwidth if `acs_highest_bandwidth 1`; otherwise any bandwidth. |

If the target bandwidth differs from the current one, the current channel
is not a "keep" candidate, so a switch follows whenever a valid channel
exists at the target bandwidth.

### Step 2: Common preferences

The radio's preferences are merged with those of the downstream radios that
will follow its channel (§7.1).

### Step 3: Filter

A channel is dropped if any of these apply:

- reason **DFS NOP** or **regulatory disallowed**;
- not in `acs_channels_2g` / `_5g` / `_6g` (when set). An 80/160 MHz
  block passes when any of its control channels is listed;
- `acs_skip_dfs 1` and the channel is DFS;
- `acs_prevent_cac 1` (default) and the channel is **DFS usable**
  (would need a CAC);
- background CAC is supported and `preclear_dfs 1`, and the channel is DFS
  usable (the controller waits for the background CAC to clear it instead);
- the run was started by the metrics trigger and the channel is DFS
  usable: a reaction to interference is not worth a CAC first.

### Step 4: Rank

1. `best` = the highest preference among the remaining candidates.
2. `best_bw` = the widest bandwidth among the candidates with that
   preference.
3. **Keep**: if the current channel has preference `best` and the current
   bandwidth is at least `best_bw`, nothing changes (status `current_best`).
   For a metrics-triggered run the current channel is also kept when
   `best` exceeds its preference by less than 2 steps.
4. **Switch**: otherwise pick **at random** among the candidates with
   preference `best` at `best_bw`. The random pick spreads neighbouring
   networks across equally good channels.

### Step 5: Control channel and request

For bandwidths above 40 MHz, the control channel is the 20 MHz channel
inside the block with the highest preference, chosen among the channels in
`acs_channels_*` when that list is set. The request carries the
agent's own preference table with every channel lowered to "least
preferred", and the chosen channel set to 15. Other channels therefore
remain valid fallbacks for the agent.

---

## 6. How the agent scores channels

The agent's scores are the only measure of channel quality ACS uses. They
are produced by libwifi (`wifi_get_band_opclass_pref()`, `chlist.c`) and
mapped to 0–15 by map-agent. Each report reads the driver's current survey
and DFS state; nothing is cached per scan.

The inputs are the channel's busy factor (survey airtime), noise (ANPI), the
number of neighbouring BSSs, the maximum TX power, and the DFS state.

### 6.1 20 MHz score

From the driver survey of each channel:

```
busy  = (busy_time - rx_self_time) / active_time      # own BSS rx not counted
score = 100 - busy%                                   # 0..100
```

When there is no survey data for a channel, the score is *unknown* (255).
When the driver gives no noise value, noise defaults to -90 dBm.

### 6.2 Opclass/channel score

| Stage | 20 / 40 MHz | 80 / 160 MHz |
|---|---|---|
| Base | Average of subchannel scores | Average of **all** subchannel scores (4 or 8) |
| Unknown | Any unknown subchannel makes the whole channel unknown | same |
| Noise | `−(noise + 95)` if noise > -95 dBm, using the worst subchannel | same |
| Neighbours | `−3 × BSS count` on overlapping channels | **not applied** |
| Tx power | `−3 × (best max tx − channel max tx)` dB | same |

On 2.4 GHz, channels other than 1/6/11 get score 1.

### 6.3 Mapping to preference

```
unknown (255)  → 14
score 0..100   → score × 14 / 100   (minimum 1 if score > 0)
```

The agent never reports 15. Channels outside the agent's own UCI `channels`
list are lowered to 1.

---

## 7. Multi-hop networks

### 7.1 Shared channel across the Wi-Fi chain

A repeater connected over Wi-Fi on the same band ends up on its parent's
channel. ACS therefore chooses for the whole chain
(`cntrl_acs_radio_common_opclass()`). For every node that reaches the radio
over an unbroken chain of same-band Wi-Fi backhaul hops:

- **Capability**: channels the downstream radio does not support (per its AP
  Radio Basic Capabilities) are made non-operable.
- **Preference**: if the downstream radio still runs ACS, each channel's
  preference becomes `min(own, downstream)`. The result is the best worst
  case across the chain. A downstream radio with ACS off (pinned) contributes
  only its capability, so it cannot drag the pick down.

Nodes behind an Ethernet hop or a hop on another band, nodes that are not
downstream at all, and the radio's own node are not included.

The width a repeater's bSTA negotiates on its link is not an input. A bSTA
limited to 80 MHz can operate inside its parent's 160 MHz channel.

### 7.2 Radios that are not switched

| Case | Behaviour |
|---|---|
| The radio's own bSTA is connected upstream | Skipped; the radio follows its parent's CSA. |
| `acs_prevent_bh_switch 1` and a repeater is associated to one of the radio's backhaul BSSs | Skipped; favours backhaul stability over interference avoidance. |
| The agent reports at most one channel with preference > 1 | Treated as ACS disabled on the agent side (`backoff`). |
| Channel Selection Response status 0x2 | `backoff`. |

---

## 8. DFS handling and background CAC

### 8.1 DFS state

- The controller **trusts the DFS state the agent reports**. It does not
  track CAC timers itself.
- A wide channel's DFS state is derived from its DFS subchannels:
  1. any subchannel in NOP → NOP;
  2. all available → available;
  3. all in CAC → CAC;
  4. otherwise usable.

  For example, 50/160 (36–64) is available only when 52, 56, 60 and 64 are
  all available.
- Channels the radio is currently operating on, or has passed CAC on, are
  *available*, so moving within or widening around them needs no new CAC.
- With `acs_prevent_cac 1` (default), ACS never selects a channel that
  needs a CAC.
- If a CAC is ongoing or radar is hit after a switch, the status becomes
  `best_set CAC ongoing` / `best_set CAC RADAR hit`.
- When an agent reports a channel newly in NOP (radar), ACS re-evaluates
  that radio about 5 s later (trigger `radar`). The driver has usually
  moved off the radar channel already; the recalculation lets the
  controller pick the radio's channel instead of leaving the driver's
  choice in place. A channel counts as a new hit when the remaining time
  the agent reports is close to the full period and the channel was not in
  NOP before or had less time left (an agent that reports no remaining time
  never triggers this); a channel stays known for its remaining time even
  if a report leaves it out, and a late report still counts after the
  controller has forgotten the agent.
- When the radar-blocked channels cover the channel of the reporting
  radio's Wi-Fi backhaul parent, the parent radio is re-evaluated instead,
  with the children's radar-blocked channels excluded, so the repeater can
  rejoin on this band (it follows the parent once it is back).
- With `acs 0`: a radar report from an agent with a Wi-Fi backhaul moves
  the gateway radio (and any other 5 GHz radio on the radar channels that
  has no Wi-Fi uplink of its own) to the widest non-DFS channel, pinned or
  not; agents behind a Wi-Fi uplink are never asked, they follow by CSA.
  The reporting radio is moved as well unless its own backhaul STA still
  has a link: after radar its driver picks a channel on its own, and the
  5 GHz backhaul only comes back once that radio is on the parent's channel.
  Agents on Ethernet backhaul are ignored. `acs_prevent_bh_switch 1` still
  blocks the move.
- Every new radar report raises the ubus event `radar_detected` (agent,
  radio and the 20 MHz channels newly in NOP); a resulting switch raises
  `acs_switch_request` with trigger `radar`.

### 8.2 Background CAC (`preclear_dfs`)

With `preclear_dfs 1`, the controller clears DFS channels in the background
on radios that report background CAC support in their CAC capabilities. It
runs on each Channel Preference Report from such a radio, when no clearing
request is already pending:

1. **Preconditions.** The controller must already know the radio's
   preferences and current channel (`none` otherwise), the radio must support
   background CAC (`not supported`), it must have AP interfaces (`no APs
   iface`), and no CAC may already be running on it, including one the
   device started itself (`CAC already ongoing`).
2. **Pick a channel.** The first *usable* DFS channel at the radio's current
   bandwidth, other than the current channel. When none is left at that
   bandwidth, 20 MHz channels are tried. When nothing is left, the status is
   `all clean`.
3. **Pick a method.** Only background methods are used, in this order of
   preference: MIMO dimension reduced, dedicated radio, time sliced.
4. **Request.** A CAC Request is sent (`selected` → `requested`).
5. **Track progress.** Each following Channel Preference Report updates the
   state from the channel's DFS state: CAC running → `accepted`, available →
   `done`, NOP → `radar`. A request that falls back to usable after being
   accepted is `rejected`; one that never completes is `timeout`.
6. **Recalculate.** A successful CAC triggers an ACS recalculation (§3), so
   the newly available channel can be selected.

The channel state moves `usable` → `CAC` → `available` (cleared) or `NOP`
(radar detected).

`trigger_channel_clearing` (§10) starts the same clearing on demand.

---

## 9. Configuration

All options live in the `channel_plan` section of `/etc/config/mapcontroller`.

```
config channel_plan
	option acs '1'
	option acs_timeout '3h'
	list   acs_time '03:00'
	option acs_skip_dfs '0'
	option acs_prevent_cac '1'
	option acs_highest_bandwidth '0'
	option acs_scan_before_recalc '1'
	option acs_prevent_bh_switch '0'
	option acs_channels_2g '1 6 11'
	option acs_channels_5g '36-64 100-112'
	option acs_channels_6g '5 21 37'
	list   acs_disable_chipset '0x14e4'
	option preclear_dfs '1'
```

| Option | Default | Description |
|---|---|---|
| `acs` | `0` | Master switch for controller-driven ACS. |
| `acs_timeout` | unset (off) | Periodic recalculation interval, e.g. `3h`. Ignored when `acs_time` is set. |
| `acs_time` | unset | List of `HH:MM` times for scheduled recalculation (§9.1). |
| `acs_time_jitter` | `0` (off) | Spread the `acs_time` slots across deployments (§9.1). `1` enables a one hour window; or give an explicit duration, e.g. `30m`. Capped at 24 h. |
| `acs_skip_dfs` | `0` | Never select DFS channels. |
| `acs_prevent_cac` | `1` | Never select a channel that would need a CAC (DFS usable). |
| `acs_highest_bandwidth` | `0` | Target the highest bandwidth on 2.4/6 GHz. 5 GHz always targets the widest CAC-free bandwidth. |
| `acs_scan_before_recalc` | `1` | Request a fresh scan before each recalculation. |
| `acs_prevent_bh_switch` | `0` | Do not switch a radio that has a repeater associated to its backhaul BSS. |
| `acs_channels_2g/5g/6g` | unset (all) | White list of channels per band: single channels and inclusive ranges, e.g. `'36-64 100-112'`. The band comes from the option suffix, so channel numbers are never ambiguous. It restricts the control channel: an 80/160 MHz block is allowed when any of its control channels is listed, and its unlisted channels may still be used as secondary channels. |
| `acs_disable_chipset` | `0x14e4 brcm broadcom` | Chipset vendors that turn automatic ACS off for the whole network (§9.2). |
| `preclear_dfs` | `0` | Background CAC of DFS channels (§8.2). |

Related node policy: `report_metric_periodic` (default 5 s) sets how often
agents send the radio metrics that feed the metrics trigger.

### 9.1 `acs_time`

A recalculation starts at each configured time and runs to completion. The
metrics trigger and `acs_timeout` are suppressed, so ACS runs only on
schedule. A manual `trigger_acs` and a radar report still start a
recalculation at any time. The schedule needs a synced clock; while the
time is not set, it is retried every 60 s.

`acs_time_jitter` adds a per-controller offset to every slot. In a dense
area many identically configured meshes would otherwise replan at the same
minute and race for the same channel. The offset is derived from the
controller AL MAC, so it is fixed for a given device (the same time every
night) but differs between neighbours. The value is the width of the
window: `30m` offsets each slot by a stable amount in `[0, 30m]`, `1`
is shorthand for a one hour window, `0` (the default) disables it.

### 9.2 `acs_disable_chipset`

- Values are chipset vendor strings, compared case-insensitively against the
  vendor each agent reports per radio in the Device Inventory TLV of its AP
  Capability Report.
- When any agent matches, automatic ACS recalculation, channel selection
  requests and background CAC are suppressed for **every** node, not just
  the matching one.
- An explicit `trigger_acs` or `trigger_channel_clearing` still runs. Only
  the automatic triggers are held back: periodic, scheduled, metrics-driven
  and the pref-report follow-up.
- Setting the list replaces the default. Set it to `none` to match nothing
  and keep ACS running regardless of who joins.
- An agent that sends no Device Inventory TLV, or an empty chipset vendor,
  cannot be matched and keeps ACS enabled.

### 9.3 Typical profiles

| Goal | Settings |
|---|---|
| React to interference at any time (default) | `acs 1` |
| Change channels only at night | `acs 1`, `list acs_time '03:00'` |
| Regular reassessment and interference reaction | `acs 1`, `acs_timeout '6h'` |
| Never disturb a Wi-Fi backhaul | `acs 1`, `acs_prevent_bh_switch 1` (plus `acs_time` to still re-evaluate at night) |
| Latency-sensitive, no DFS | `acs 1`, `acs_skip_dfs 1` |
| Use DFS without an outage | `acs 1`, `preclear_dfs 1` (hardware with background CAC) |

---

## 10. ubus interface

### Trigger a recalculation

```sh
ubus call map.controller trigger_acs '{"agent":"aa:bb:cc:dd:ee:ff","band":5}'
```

| Argument | Description |
|---|---|
| `agent` | AL MAC of the agent (default: all agents) |
| `band` | 2, 5 or 6 (default: all bands) |
| `opclass` | Restrict the choice to this opclass |
| `bandwidth` | Restrict to this bandwidth; `0` = highest |
| `skip_dfs` | Override `acs_skip_dfs` |
| `prevent_cac` | Override `acs_prevent_cac` |

`trigger_acs` decides **immediately from the last reported preferences**:
there is no scan and no preference query. It runs even when `acs_time` or
`acs_disable_chipset` would hold automatic ACS back. Run a scan first if
fresh data is wanted. The reply lists the resulting per-radio status.

### Trigger background CAC

```sh
ubus call map.controller trigger_channel_clearing '{"agent":"aa:bb:cc:dd:ee:ff"}'
```

### Inspect

```sh
ubus call map.controller status        # per-radio acs_request, cleanup_request
ubus call map.controller timers        # acs_timeout/acs_time: ms to next run; acs_time_jitter: applied offset (s)
```

ACS state per radio:

```json
{
    "acs_request_age": 21,
    "acs_request": [{
        "status": "best_set",
        "channel": 58,
        "bandwidth": 80,
        "agent": "aa:bb:cc:dd:ee:ff",
        "radio": "11:22:33:44:55:66"
    }]
}
```

Background CAC state per radio:

```json
{
    "cleanup_request_age": 84,
    "cleanup_request": [{
        "status": "all clean",
        "channel": 58,
        "opclass": 128,
        "agent": "aa:bb:cc:dd:ee:ff",
        "radio": "11:22:33:44:55:66"
    }]
}
```

`*_request_age` is the number of seconds since the last state change. `mid`
is shown while a request is outstanding.

Each radio's preferences are also listed per channel:

| Field | Meaning |
|---|---|
| `channel` | Channel number (centre channel for 80/160 MHz) |
| `preference` | Score 0–15, higher is better |
| `reason` | `non-dfs`, `dfs-usable`, `dfs-available`, … |
| `cac_methods` | Bitmask of supported CAC methods |
| `cac_time` | Required CAC duration in seconds |

### Channel history

```sh
ubus call map.controller dump_channel_history '{"agent":"aa:bb:cc:dd:ee:ff","radio":"11:22:33:44:55:66"}'
```

Both arguments are optional; without them every radio of every agent is
listed. For each radio it shows ACS counters and its last 16 channel switch
requests and the channel changes ACS did not solicit, oldest first:

```json
{ "radios": [ {
    "agent": "aa:bb:cc:dd:ee:ff",
    "radio": "11:22:33:44:55:66",
    "band": 5,
    "stats": {
        "recalculations": 14,
        "switch_requests": 2,
        "unsolicited_changes": 1,
        "switch_requests_by_trigger": { "unknown": 0, "metrics": 1, "periodic": 0,
                                        "schedule": 1, "cac": 0, "manual": 0,
                                        "radar": 0 }
    },
    "history": [
        { "age": 5120, "trigger": "schedule",
          "from": { "channel": 52, "bandwidth": 80, "opclass": 128 },
          "to": { "channel": 40, "bandwidth": 160, "opclass": 129 } },
        { "age": 300, "trigger": "metrics",
          "metric": { "name": "obss", "previous": 40, "current": 75, "threshold": 30 },
          "from": { "channel": 40, "bandwidth": 160, "opclass": 129 },
          "to": { "channel": 36, "bandwidth": 160, "opclass": 129 } },
        { "age": 40, "trigger": "unsolicited",
          "from": { "channel": 36, "bandwidth": 160, "opclass": 129 },
          "to": { "channel": 100, "bandwidth": 160, "opclass": 129 } }
    ]
} ] }
```

- `recalculations` counts how often ACS ran its channel decision for the
  radio, including runs that keep the current channel or find no valid
  candidate. A radio skipped beforehand, because of `backoff` or because
  its current channel is not known yet, is not counted.
- `switch_requests` counts the Channel Selection Requests sent. A request
  is not a completed switch: the agent can decline it, the driver can hold
  it for a CAC, or radar can cancel it.
- `unsolicited_changes` counts channel changes an agent reported that do
  not complete an ACS switch request: driver moves after radar or at the
  end of a non-occupancy period, the driver's own channel choice, a
  zero-wait DFS stop on a non-DFS channel during a CAC, or a channel set
  outside ACS. They are listed in `history` with trigger `unsolicited`
  and are not counted in `switch_requests`.
- Each `history` entry has the same fields as the `acs_switch_request`
  event below, plus `age`, the seconds since the request or change.
- Counters and history start empty when the controller starts, and again
  when the radio is recreated, for example after its agent leaves and
  rejoins.

### Switch request events

Each channel switch ACS requests is published as a `map.controller` event,
with what triggered it and what was chosen:

```sh
ubus listen map.controller
```

```json
{ "map.controller": {
    "event": "acs_switch_request",
    "data": {
        "agent": "aa:bb:cc:dd:ee:ff",
        "radio": "11:22:33:44:55:66",
        "band": 5,
        "trigger": "metrics",
        "metric": { "name": "obss", "previous": 40, "current": 75, "threshold": 30 },
        "from": { "channel": 52, "bandwidth": 80, "opclass": 128 },
        "to": { "channel": 40, "bandwidth": 160, "opclass": 129 }
    } } }
```

| Field | Meaning |
|---|---|
| `trigger` | `metrics`, `periodic`, `schedule`, `cac`, `manual`, `radar`, or `unknown` |
| `metric` | Only for `metrics`: which metric rose, its previous and current 300 s snapshot, and the threshold the rise exceeded. `obss` is the airtime used by other BSSs, 0–255 for 0–100 %; `anpi` is the noise level in 0.5 dB steps (§3.1) |
| `from` | The radio's control channel, bandwidth and opclass as last reported by its agent in an Operating Channel Report. The bandwidth is the widest opclass the agent reported, so it can be lower than the radio really uses if the agent leaves out the wider one |
| `to` | The control channel, bandwidth and opclass requested |

The same request is logged at info level on the `channel` log feature, so it
appears wherever mapcontroller logs: in syslog when started with `-l`, or in
`/tmp/mapcontroller.log`:

```
ACS: agent aa:bb:cc:dd:ee:ff radio 11:22:33:44:55:66 switch request 52/80 -> 40/160 (opclass 129) trigger metrics (obss 40 -> 75, > +30) mid 10648
```

Whether the switch then happens shows in the radio's `acs_request` status
(§11.1) and in the `channel_changed` event.

### Unsolicited channel changes

A channel change in an agent's Operating Channel Report that does not
complete an ACS switch request is counted in `dump_channel_history` and logged
at info level:

```
ACS: agent aa:bb:cc:dd:ee:ff radio 11:22:33:44:55:66 channel changed 36/160 -> 100/160 (opclass 129) not solicited by ACS
```

Every change is still published as a `channel_changed` event, whoever
initiated it; one that follows an `acs_switch_request` for the same radio
and channel was requested by ACS. The event carries the widest opclass with
its `channel` (the centre channel for 80 and 160 MHz) and the primary as
`ctrl_channel` with the `bandwidth`, so a move inside a block, such as
56/160 to 36/160 with the centre staying at 50, is reported too.

---

## 11. Status values

### 11.1 ACS (`acs_request`)

| Status | Meaning |
|---|---|
| `skipped` | No recalculation has run yet |
| `scan requested` / `scan done` | Fresh scan in progress / finished |
| `insufficient_data` | No preferences known, or no valid candidate |
| `current_best` | Current channel kept |
| `best_selected` | Channel chosen, request not yet sent |
| `best_requested` | Channel Selection Request sent (`mid` shown) |
| `best_accepted` / `best_rejected` | Agent's Channel Selection Response |
| `best_set` | Operating Channel Report confirms the new channel |
| `best_set timeout` | No confirmation within 30 s + CAC time |
| `best_set CAC ongoing` / `best_set CAC RADAR hit` | The target needed a CAC / radar was detected |
| `skipped - bsta connected` | Radio follows its parent (§7.2) |
| `backoff` | The agent declined controller ACS for this radio |

### 11.2 Background CAC (`cleanup_request`)

| Status | Meaning |
|---|---|
| `none` | Preferences or current channel not known yet |
| `not supported` | The radio does not support background CAC |
| `no APs iface` | The radio has no AP interfaces yet |
| `CAC already ongoing` | A CAC is already running on the radio |
| `selected` | Channel chosen for background CAC |
| `requested` | CAC Request sent |
| `accepted` | The radio is running the CAC |
| `done` | CAC passed; the channel is available |
| `radar` | Radar detected; the channel is in NOP |
| `rejected` | The radio dropped or refused the CAC |
| `timeout` | The CAC exceeded its expected duration |
| `all clean` | No usable DFS channel is left to clear |

---

## 12. Logging and troubleshooting

Enable channel logging:

```sh
ubus call map.controller log '{"feature":"-all, +channel", "level":3}'
cat /tmp/mapcontroller.log
```

Levels: 1 errors, 2 warnings, 3 info, 4 debug. `/tmp/mapcontroller.log` is a
FIFO and blocks until something writes to it.

Key messages, in the order they appear during a cycle:

| Message | Meaning |
|---|---|
| `metrics[i] radio (ch/bw vs ch/bw) … anpi X (ΔX) obss Y (ΔY) …` | 300 s metrics snapshot with deltas |
| `issue ACS recalc due to metrics (request fresh pref)` | Metrics trigger fired; the preceding `metrics[i]` line shows why |
| `acs setup recalc timer N seconds` | Periodic/scheduled run armed |
| `acs node … scan request (short\|full)` | Scan sent |
| `acs node channel recalc … skip_dfs … prevent_cac …` | Decision started, with effective policy |
| `widest bandwidth N` | 5 GHz target bandwidth |
| `acs common: peer … merged (capability + preference)` / `(capability only, pinned)` | Downstream radio included |
| `current channel N is the best` | Kept |
| `best chan C/BW opclass O` | Chosen |
| `switch to best channel C/BW ctrl X mid M` | Request sent (info level) |
| `skip switch - bsta link` | Radio follows its parent |
| `CSA a/b -> c/d reset metrics` | Switch observed; metrics history reset |
| `dfs radio preCAC …` / `preCAC run chan C opclass O` | Background CAC decision / request sent |

Agent side: enable debug logging in map-agent and libwifi to see the
`stage1…stage4` score breakdown per channel.

### Common questions

**The radio stays on a busy channel for a long time.** Expected without
`acs_timeout` or `acs_time`: the metrics trigger only fires on a sudden
worsening. Configure a schedule or a periodic interval.

**The channel changes during the day.** The metrics trigger is active.
Set `acs_time` to restrict changes to a maintenance window.

**ACS never moves the repeater's radio.** By design: a radio with a
connected bSTA follows its parent.

**ACS widened 5 GHz to 160 MHz on the first recalculation.** By design: 5 GHz
targets the widest CAC-free bandwidth, and a bandwidth change always
switches.

**ACS ignores DFS channels.** With `acs_prevent_cac 1`, only DFS channels that
have already passed CAC are used. Enable `preclear_dfs` on hardware with
background CAC, or set `acs_prevent_cac 0` to accept a CAC outage.

---

## 13. Design properties and limitations

- **Quality comes only from agent scores.** Preferences are integers from 0
  to 14, about 7 score points per step. There is no hysteresis: any higher
  preference wins.
- **Bandwidth first on 5 GHz.** The widest CAC-free bandwidth is targeted
  before channel quality is compared. A wider but busier block can win over
  a quiet narrower one.
- **The metrics trigger watches only the current channel**, and only for
  worsening.
- **Short scans and wide channels.** A short scan samples one 20 MHz channel
  per 80 MHz block, while 80/160 MHz scores average all subchannels from
  the driver's survey data. Subchannels that were not scanned use older
  survey data. If any subchannel has no data at all, the block scores
  *unknown*, which maps to preference 14, the highest the agent reports.
- **No neighbour-count penalty for 80/160 MHz** channels.
- **Noise has a small effect.** It only subtracts `noise + 95` points.
  Drivers that report a constant noise floor (for example -92 dBm) give it
  almost no weight.
- **Channel white list and wide channels.** `acs_channels_5g` restricts the
  control channel only. With `'36-64 100-112'`, 100/160 is allowed with a
  control channel in 100-112, and 116-128 are used as secondary channels.
  The list does not keep a wide channel off DFS: `'36-48'` allows 36/160,
  which includes DFS 52-64. Use `acs_skip_dfs` for that.
- **The controller trusts the agent's DFS state** and has no CAC
  bookkeeping of its own.
- **Background CAC clears one channel at a time** per radio, and only at the
  current bandwidth or 20 MHz.
