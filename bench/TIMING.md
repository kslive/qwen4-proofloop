# Active time

[Home](../README.md) · [Paired study](RESULTS.md) · [Field tests](FIELD.md) · [Paired counters](results.json) · [Field counters](elapsed.json)

## Original attempts

Each row shows the first attempt for the same project in two modes. A square marks a failed delivery even if the program passed all functional checks. The chart excludes repeats and later diagnostic runs.

![Control and full-loop time per project with each outcome](../art/timing.svg)

## Time and completion

| Group | Delivered | Fastest | Median | Slowest | Median of deliveries |
|:--|--:|--:|--:|--:|--:|
| Matched · Control | 9/12 | 2:36 | 4:00 | 23:47 | 3:47 |
| Matched · Full | 9/12 | 3:36 | 7:23 | 37:18 | 6:57 |
| Short · Legacy | 6/6 | 0:14 | 0:17 | 1:03 | 0:17 |
| Short · Solo | 6/6 | 0:18 | 0:27 | 1:06 | 0:27 |
| Short · Team | 6/6 | 0:18 | 0:25 | 1:34 | 0:25 |

Times are minutes and seconds, rounded after calculating the median. The final column excludes failures. The other time columns include every recorded attempt. A short attempt may have stopped before delivery.

The counter adds recorded model time and visible check time in the controller. It excludes queueing, pauses between sessions, loading the model, work lost before a response was saved, the hidden audit and separate worker time. Use it to understand recorded work. Actual elapsed time can differ.

## Field attempts

| Group | Task | Mode | Active time | Delivery |
|:--|:--|:--|--:|:--|
| Short | Ribbon | Legacy | 0:23 | Pass |
| Short | Quarry | Legacy | 0:17 | Pass |
| Short | Nacre | Legacy | 0:14 | Pass |
| Short | Trill | Legacy | 1:03 | Pass |
| Short | Orbit | Legacy | 0:17 | Pass |
| Short | Ferry | Legacy | 0:18 | Pass |
| Short | Ribbon | Solo | 0:49 | Pass |
| Short | Quarry | Solo | 0:18 | Pass |
| Short | Nacre | Solo | 0:29 | Pass |
| Short | Trill | Solo | 1:06 | Pass |
| Short | Orbit | Solo | 0:24 | Pass |
| Short | Ferry | Solo | 0:26 | Pass |
| Short | Ribbon | Team | 0:59 | Pass |
| Short | Quarry | Team | 0:20 | Pass |
| Short | Nacre | Team | 0:18 | Pass |
| Short | Trill | Team | 1:34 | Pass |
| Short | Orbit | Team | 0:23 | Pass |
| Short | Ferry | Team | 0:27 | Pass |
