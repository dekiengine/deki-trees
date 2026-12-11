# Changelog

Notable changes to `deki-trees`. Engine and editor changes are in the
[engine changelog](https://github.com/dekiengine/deki-engine/blob/master/CHANGELOG.md).

## Unreleased

### Changed
- Code moved off C idioms, with no change in behaviour: `()` in place of
  `(void)` in parameter lists.

## 0.50.0

### Added
- **A profiling scope** for growing a tree, shown in the editor Profiler's
  Timeline.
- **Tree.** A component that grows a tree from a few numbers and gives it to
  the Mesh on the same object to draw. Presets: Oak, Aspen, Tupelo, Fir, and
  Custom for a tree of your own.
- **Weber and Penn's model.** The wood is grown as "Creation and Rendering of
  Realistic Trees" (1995) grows it: stems at levels, each with the paper's
  numbers, which Custom shows.
- **Masses of leaves.** A broadleaf crown is a few solid masses found from
  where its branches put their leaves, with leaf cards only round their
  surfaces, all lit as one crown. **Masses** sets how many. A conifer has a
  solid hull inside its fronds instead (**Hull**).
- **Detail.** The share of its leaf cards a tree keeps, for a small board.
- **Trees far away.** A tree small on the screen draws fewer leaf cards: its
  leaves give way, a card at a time, to a smaller set of larger ones drawn
  into the crown, so its outline stays where it was. Nothing to set.
- `GrowTree()`, the generator on its own.
