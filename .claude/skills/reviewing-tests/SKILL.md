---
name: reviewing-tests
description: Use after writing or changing a test and before running it, to check the rules tests/tests/test_format.py cannot.
---

# Reviewing a test

Rules and API are in `writing-tests`.

- [ ] It is at the lowest level that can see the behaviour.
- [ ] Each docstring line says what is checked, and the assertions check exactly that, no less.
- [ ] It would fail if the feature were broken: it asserts the effect (database, money, what is on screen),
      not only `reply.ok`; a refusal test also checks the reason and that nothing changed.
- [ ] Every wait is `wait.until` on a real condition with a `message`; no timing assumptions; rows the server
      writes in the background are awaited.
- [ ] It does not depend on test order or leftover state (UI: bags, money, position, open windows).
- [ ] Everything it creates is cleaned up, also when it fails (fixtures, `make_plot.name()` / `.track()`).
- [ ] UI actions are real clicks and keys; `game.lua` only observes or prepares what a player cannot do.
- [ ] No use of infra internals where the API does it; helpers specific to the file stay in it.
- [ ] No assertion weakened; an xfail is strict, has `raises=`, a reason and a comment.
- [ ] Names, comments and texts are in English.

Then run `tests/run.sh test_format.py`, and after that the test itself (`running-tests`).
