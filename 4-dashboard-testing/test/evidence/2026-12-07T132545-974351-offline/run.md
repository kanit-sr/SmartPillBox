# Offline test run

Started 2026-12-07T13:25:45.974351+07:00

Base Git revision `474dc9dafd0735377e20049904407cb3056f7f25` with working-tree edits recorded in manifest.json.

Python/Node versions, commands and source hashes are in [manifest.json](manifest.json).

| Check | Result | Output |
|---|---|---|
| fixture | PASS | [fixture.txt](fixture.txt) |
| checker | PASS | [checker.txt](checker.txt) |
| dashboard | PASS | [dashboard.txt](dashboard.txt) |
| bridge | PASS | [bridge.txt](bridge.txt) |
| mock-preview | PASS | [mock-preview.txt](mock-preview.txt) |

REST calls use mocked NETPIE. UI tests use a simulated DOM.

Firmware build, physical hardware, live NETPIE/LINE, browser visual checks and field measurements are NOT RUN by this command.
