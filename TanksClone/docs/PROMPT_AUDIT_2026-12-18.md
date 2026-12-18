# Prompt / comment audit — 2026-12-18

**Scope:** the agent instruction files (`CLAUDE.md` x2, `AGENTS.md`, `memory.md`, `.agents/rules/*.md`, `.continue/rules/project.md`, `REFACTORING.md`), the one LLM harness (`tools/tune_loop.py`, which also loads `docs/AI_TUNING.md` and `docs/AI_BOT_MANUAL.md`), and the `//` comments in `Classes/` (796 files, about 1,290 comment lines).
**Not checked:** `cocos2d/` and `libs/` (both symlinks), `build/`, `dist/`, and `.claude/settings.json`. The audit doesn't read settings files, so the claim at `workflow.md:15` about that file wasn't verified. `.env` files, credential files, private keys, and a coding agent's settings and MCP files are outside this audit, so a prompt or model ID kept in one may not have been checked. Git history wasn't used.
**Target model:** Claude Opus 5.5 for the agent config files. For `tune_loop.py`, Claude Haiku 5.5 plus a local 8B Qwen model.

This audit did not run your code or prompts, so it hasn't measured what any change does on your project. Test each change before you rely on it.

## Summary
The most important problems are three stale facts in the rule files: `-FullCheck` doesn't exist, the ViewModel `*Vm` suffix contradicts the code, and the `MathTypes.h` path is wrong. There's also a conflict between "push only when asked" and the push-every-item workflow. The code comments are in good shape: every identifier mentioned in a comment exists in the code or is a credited external API (ImGui, Win32). No commented-out code was found. Only 4 comments are misleading or tell change history.

Counts: Group 2 (config files) 7 · Group 1 (pressure language) 2 · harness 2 · code comments 4.

## Findings — config files (high confidence: the repository contradicts them)
| # | Location | Evidence | Problem | Action |
|---|---|---|---|---|
| 1 | `.agents/rules/workflow.md:11` | `verify.ps1 -FullCheck -TestMode short (builds MSVC Debug/Test/Release + clang_check.py)` | `verify.ps1` has no `-FullCheck` parameter. `clang_check.py` runs only from `tools/menu.ps1` item 8. | rewrite |
| 2 | `.agents/rules/architecture.md:12` | `ViewModel uses *Vm / *State (TankVm, HudState)` | No `*Vm` class exists. `code-style.md:9` says `*State` only. The two files contradict each other. | rewrite to `*State` |
| 3 | `.agents/rules/architecture.md:14` | `model/MathTypes.h` | The file is now `model/base/MathTypes.h`. | rewrite |
| 4 | `.agents/rules/code-style.md:26` | `New files go into .vcxproj and .vcxproj.filters.` | Contradicts `workflow.md:7` ("never edit `.vcxproj` manually"). `sync_vcxproj.py` adds new files through `verify.ps1`. | rewrite |
| 5 | `memory.md:7` vs `workflow.md:21-22` (+ user memory "merge to master each item") | `push only when asked` vs `Fast-forward master… Then commit and push` | Two opposite rules about pushing. This is an approval gate, so you have to decide which one stays. | **flag** |
| 6 | `memory.md:18` vs `verify.ps1:2` | memory lists `--test=full (ask user first)`. verify lists `short…none` and has no `full`. | `workflow.md:9` says "Ask before `full`", but `verify.ps1` doesn't accept `full`. That only works through the exe directly. Minor. | flag |
| 7 | `workflow.md:27` | `dist\Test\TanksClone.exe --showcase` | The dev loop builds to `build\cmake-clang-test\bin\…`. `dist/` is gitignored packaging output, so this path may be stale. | flag (low) |

## Findings — pressure language (medium)
| # | Location | Evidence | Action |
|---|---|---|---|
| 8 | `workflow.md:17` | `## Review Before Commit (very important)` | remove "(very important)". Step 4 already gives the real reason ("do not skip it for small changes"). |
| 9 | `memory.md:13` | `All docs and rules files MUST be in English.` | rewrite at normal volume |

## Findings — harness `tools/tune_loop.py`
| # | Location | Evidence | Problem | Action |
|---|---|---|---|---|
| 10 | `:243` + `parse()` `:272-278` | `Reply with ONLY one JSON object, no other text` + regex `\{.*\}` | JSON-forcing scaffold. For the Haiku lane, the `claude -p` CLI can return validated JSON (`--output-format json` / schema options), so a malformed answer wouldn't waste a whole iteration. The 8B lane still needs the prompt line, so keep it. | flag (medium, Haiku lane only) |
| 11 | `:217`, `:242` | `do not touch them again`, `(forbidden)`, `WINS`, `CURRENT` in caps | Emphasis aimed at the 8B model. It's probably load-bearing there, so don't change it without a tuning run on both lanes. | flag (low) |

Other harness parts are fine: the context-limit warning, history kept to the last 12/40 entries, and the exact-repeat rejection.

## Findings — `//` code comments
| # | Location | Evidence | Problem | Action |
|---|---|---|---|---|
| 12 | `Classes/game/ObjectsFactory.cpp:148` | `default: // TODO: ground` | `EObjectType::Ground` exists but the factory silently returns null for it. The TODO doesn't say whether that's intended. | rewrite: `// Ground is built by LevelScenery, not as an object` if that's true, or log an error |
| 13 | `Classes/view/cocos/NodeFactory.cpp:438` | `default: // TODO: node, image view, button, label` | It lists all the other `ENodeType` values as unhandled, with no owner or reason. | same: state the real intent or handle the cases |
| 14 | `Classes/view/cocos/fx/GroundShadow.cpp:239` | `…the far end reaches where the copy used to float.` | Refers to an old implementation (a floating copy) that a reader can't see. `code-style.md:48` forbids change history. | rewrite: `…the far end reaches where the object would be at ground height.` |
| 15 | `Classes/tests/unit/engine/ReplayLevelTests.cpp:240-245` | `…(before the scene was given an unlimited event budget)… the timer manager no longer budgets…` | Investigation history inside a test comment. Keep the open-seed list and the replay instructions, and move the history to `docs/`. | rewrite |

Checked and OK: `ObjectsFactory.cpp:270` "physics world" means the project's own `IPhysicsWorld`, not box2d. `TFunction.h:134` mentions `std::function` correctly, since that file is in `templates/` where it's allowed.

## Proposed diff (not applied)
```diff
--- .agents/rules/workflow.md
-- **Big task sign-off:** `powershell -NoProfile -ExecutionPolicy Bypass -File tools\verify.ps1 -FullCheck -TestMode short` (builds MSVC `Debug`/`Test`/`Release` + `clang_check.py`).
+- **Big task sign-off:** `tools\verify.ps1 -TestMode short`, then `python tools\clang_check.py` (strict compile check, must report 0 problems).
-## Review Before Commit (very important)
+## Review Before Commit
--- .agents/rules/architecture.md
-- **Distinct class names per layer:** Model uses plain domain names (`Tank`, `GameObject`), ViewModel uses `*Vm` / `*State` (`TankVm`, `HudState`), View uses ...
+- **Distinct class names per layer:** Model uses plain domain names (`Tank`, `GameObject`), ViewModel uses `*State` (`GameObjectState`, `HudState`), View uses ...
-... Uses `model::Vec2f`, `RectF`, `Color` (`model/MathTypes.h`); ...
+... Uses `model::Vec2f`, `RectF`, `Color` (`model/base/MathTypes.h`); ...
--- .agents/rules/code-style.md
-- New files go into `.vcxproj` and `.vcxproj.filters`.
+- New files reach `.vcxproj` / `.vcxproj.filters` through `verify.ps1` (`sync_vcxproj.py`); do not edit them by hand.
--- memory.md
-- All docs and rules files MUST be in English.
+- Docs and rule files are in English.
--- Classes/view/cocos/fx/GroundShadow.cpp
-	// ... the far end reaches where the copy used to float.
+	// ... the far end reaches where the object would stand at ground height.
```
Findings 12, 13 and 15 need your intent, and 5 needs your decision, so they aren't in the diff.
