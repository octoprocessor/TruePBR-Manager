# Where this app is going

1. **The goal.** Manage a whole Skyrim landscape mod from this tool.
2. **What that means.** Sets, their art, their families, the preview, the export, and the records that
   put them in the game, all in one place instead of four.
3. **What the plan is.** Three parts, in this order: an own shell, Families, then record generation.

## Own shell, not a fork's layout

1. **Make the app my own app instead of a fork of the original layout.**
2. **Three sections, chosen in the top right**, the way the Phone Policy app does it.
3. **The Render window lives in one section only**, so it can be set up first and it costs nothing
   while the other sections are in use.
4. The layout also changes what gets built. Rendering is the heaviest part of the app and a set edit
   does not need it.

### The three sections (proposal, names open)

1. **Sets.** The texture set list, the family tree, the slot editor, the feature toggles, the
   parameters. No renderer.
2. **Render.** The 3D render window, the 2D map view, the lighting and scene controls, and the
   screenshots. The renderer is created when this section is first opened, and nothing else in the app
   touches it.
3. **Mod.** Export target, JSON export, the record work: which landscape textures and texture sets the
   mod owns, what goes into the plugin, and the build button.

## Families

1. **A Family is a base set plus the sets derived from it.**
2. A season family is the case that matters: one base set and `_AUT` `_SPR` `_SUM` `_WIN` children.
3. **Each child, each slot, says one of four things:**
   1. **inherited** - it uses the base set's source for that slot, and follows the base when the base
      changes.
   2. **overridden** - it has its own source for that slot.
   3. **added** - the base has no such slot and this child does.
   4. **removed** - the base has the slot and this child does not.
4. **That covers every seasonal shape**: a family where all maps are the same, one where all maps are
   new, one where some maps change, and one where a map is only in some seasons.
5. **Why it is worth doing.** The project audit of 2026-12-25 found 73 duplicate set names and 37
   duplicate matches across 64 projects, and the duplicate names are the "several sets, one output"
   shape that a family does not have.
6. **A family is also where sharing is safe.** Today the same source is attached to several sets, and
   a later edit to one of them drifts. Inside a family an inherited slot has one source by
   construction.

## Manage the whole mod, including the records

1. **The mod is not only the art and the JSON.** The landscape records are what put a set in the world.
2. **Two outputs to build:**
   1. **JSON config for the mesh patcher** - `PBRNIFPatcher` entries, what the exporter writes today.
   2. **Records** - the landscape texture sets and landscape textures, created or edited in a plugin.
3. **Two ways to write the records:**
   1. **An xEdit script** (`.pas`), which the user runs in xEdit. It is the safe route and it is what
      this workspace already uses for record edits.
   2. **A plugin written directly.** It can be an override plugin that masters the winning plugin, or
      it can edit the mod's own plugin. The workspace already copies records byte for byte and patches
      single fields, which is the precedent for this route.
4. **Every record write is a diff the user can read before it happens**: record id, Editor ID, field,
   old value, new value.
5. **The mod's plugin is the authoritative copy.** A staging copy is derived and stale, so the tool
   has to read and write the copy in the modlist.

## Status

1. **0P1.5.0 (2026-12-25):** Copy entries between texture sets, and Duplicate asks for a new name.
2. **Not started:** the three sections, Families, record generation.
