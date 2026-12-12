# TapeDAW

Build the Windows x64 standalone with CMake and JUCE. Keep the core state testable without JUCE or audio hardware. The project has eight stereo tracks, one shared tape coordinate and one stereo master. Preserve the supplied 1440 × 900 visual design and transport order. Follow the milestone scope in PROJECT_STATUS.md and the current requirements in Docs/SPECIFICATION.md. That document takes precedence over the original feature notes.

Keep future audio callbacks free of file access, allocation and blocking waits. Record only through valid armed destinations and protect unaffected audio during tape overwrites. Keep the audio-verified status of each revision in PROJECT_STATUS.md. Test core recording paths in CTest without devices. Avoid deleting or overwriting the per-user WorkingCassette while building or testing. Deliver complete versioned source ZIPs without build trees or downloaded dependencies.
