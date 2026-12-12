# Release candidate — source update

Implemented: shared-memory peak occupancy (recorded at write time), independent incoming/outgoing snapshots, adaptive chart width, bounded FIFO retry queue (64 messages, 100 ms timer), submitted-versus-delivered wording, optional persistent dark appearance, updated GUI assertions, Windows portable deployment script with recursive dependency checks.

Ring counters include protocol frames ($hello/$bye); chat counters exclude them. Peak is lifetime of the room, not a live semaphore count. Pending messages are not displayed as submitted until accepted by transport. No delivery acknowledgment or durable chat history is implemented. Closing discards pending messages with a confirmation or disconnect notice. A peer crash while holding a semaphore can strand that room; the lease check closes the session and a new host creates a fresh token. This is not transactional crash recovery; POSIX resources may remain after an abrupt host death.

Verified in this environment: Linux core CTest 3/3. Qt GUI and Windows build/deployment unavailable here; new GUI assertions and portable script require Windows verification. Old screenshots are explicitly archived in screenshots-previous-release, not evidence of the new UI.

## Acceptance before submission
1. Run PowerShell `powershell -NoProfile -ExecutionPolicy Bypass -File .\Run-SyncTalk.ps1 -Test -BuildOnly` on Windows.
2. Copy entire Windows-x64 folder to a clean Windows PC without Qt/MSYS2; launch twice and test local chat.
3. Test network chat on two physical computers and three clients; verify private firewall scope.
4. Kill a local peer, confirm disconnect, then create a fresh room and reconnect. Do not claim recovery of in-flight messages.
5. Capture fresh monitor screenshots in both modes, record natural conversation demo, and add actual team contributions.

## Demo conversation
Mayar: Hi Ahmed, are we meeting tomorrow?
Ahmed: Yes, at the library at ten.
Mayar: تمام، أشوفك بكرة.

## Discussion
Empty/full are counting semaphores because each tracks up to 16 slots. Mutex is binary for exclusive access. Sent means submitted to the transport, not acknowledged by the recipient. Windows uses a named event for notification; Linux uses POSIX message queues. TCP worker uses select multiplexing, not one thread per client.
