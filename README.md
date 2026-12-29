# RetroLaunch — GitHub Copilot package

## Files
- `docs/RETROLAUNCH_SPECIFICATION.md` — full converted engineering specification.
- `.github/copilot-instructions.md` — repository-wide Copilot custom instructions.
- `.github/prompts/retrolaunch-implement.prompt.md` — reusable implementation prompt for Copilot Chat/Agent.
- `AGENTS.md` — agent instructions for compatible coding agents.

## Install into a repository
Copy the contents of this package into the root of your RetroLaunch Git repository. The specification is placed under `docs/` in the recommended repository layout.

GitHub Copilot reads repository custom instructions from `.github/copilot-instructions.md`. The prompt file can be invoked from Copilot Chat where prompt files are supported. `AGENTS.md` provides an additional agent-instruction entry point for compatible tools.

## Important
The Markdown conversion preserves document text and tables, but DOCX-specific page layout and some visual formatting are not represented. Review code blocks, tables, and numbered lists before using it as a formal controlled specification.
