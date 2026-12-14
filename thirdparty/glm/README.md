# GLM 1.0.1 (vendored, unmodified)

Upstream: https://github.com/g-truc/glm, tag 1.0.1, commit 0af55ccecd98d4e5a8d1fad7de25ba429d60e863
(the `glm/` tree here is upstream's tree c6bd9c68f5a206b6342b42af4f4fb2fbdf12ece5).
Header-only. Licence: MIT / Happy Bunny (see copying.txt; MIT chosen).

Taken from the Vulkan remaster's 3rdparty/glm (c5bc87466), which vendored the same release.
Include it only through mclib/math/glm_config.h, which configures it (scalar, pinned to this
version) and reaches it by relative path, so no build needs an include directory or a package.
Plan: planning/future-features/STUFF-TO-GLM.md.
