# TanksClone

2D roguelike tank shooter in C++ (Cocos2d-x 3.17.2 now; goal: engine-independent core). MVVM: Model (pure C++, no engine types), ViewModel (display state + events), View (render adapter behind ports).

## Session start
- Read `memory.md` (short, always).
- Read a rule file only when its trigger applies; skip it otherwise:
  - `.agents/rules/code-style.md`: before writing or reviewing C++ (naming, types, containers, casts, comments).
  - `.agents/rules/architecture.md`: before adding or moving classes, managers, ports, or touching Model/View boundaries.
  - `.agents/rules/workflow.md`: before building, running tests, or finishing a task.
- Do not read at start: `ROADMAP.md` (only for plan items or when asked), `docs/ROADMAP_ARCHIVE.md`, `docs/DESIGN_NOTES.md` (only for the area you touch), `docs/history/`.
- Formatting is enforced by `.editorconfig` and `.clang-format`; never restate or hand-fix it.
