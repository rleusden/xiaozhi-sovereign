# Contributing to XiaoZhi Sovereign

Read the [security policy](SECURITY.md) before sharing diagnostics. Use the [issue chooser](https://github.com/rleusden/xiaozhi-sovereign/issues/new/choose) for ordinary bugs, hardware requests and proposals. Link related work and discuss changes to interfaces or data flows early.

## Design principles

Keep provider-specific behavior inside adapters. Explain any new cloud dependency, destination, transmitted fields and offline behavior. Preserve authentication, TLS verification, bounded buffers and separation between sessions. Document changes to message formats and compatibility with older clients.

For hardware changes, identify the board revision and SDK version. Separate host tests from observations on a physical board. Describe recovery before changing partitions or boot behavior. Call out irreversible changes explicitly and avoid requiring them for routine tests.

## Code and documentation

- Branch from current main. Keep each pull request focused on one behavior and avoid unrelated formatting changes.
- Follow the surrounding language conventions and existing module boundaries. Use descriptive names, explicit units and UTF-8 for text. Surface errors without exposing sensitive data.
- Add a regression test for a bug where practical. Explain new dependencies and update the affected README with configuration, defaults, examples and migration steps.
- Use only authorized hardware and accounts. Submit only material you can redistribute. Replace recordings, identifiers and secrets with synthetic fixtures. Review the staged diff for local files and generated artifacts.

## Verification

For gateway changes follow the [gateway setup](Docker-Gateway/README.md). With Python 3.12+, libopus and the locked dependencies installed, run from the repository root on Linux.

```sh
(cd Docker-Gateway && PYTHONPATH=src .venv/bin/python -m unittest discover -s tests -v)
```

For Astronaut changes follow the [board guide](Astronaut-sovereign/README.md) and run the host suite.

```sh
(cd Astronaut-sovereign && scripts/test.sh)
```

Exercise one expected result and one failure such as a timeout or disconnect. Use a fake provider where possible. For other firmware, include the exact build target and distinguish build-only, simulated and bench results. A software playback event alone cannot establish audible output.

Before submitting, run `git diff --cached --check` on staged edits. In the pull request, list the commands, observed outcomes, skipped checks and reasons. For documentation-only changes, check links and examples. Record any remaining uncertainty.
