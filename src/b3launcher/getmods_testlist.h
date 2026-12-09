// getmods_testlist.h -- the GET MODS checks' signed list (tests/test_launcher_getmods.cpp, the launcher's --screenshot
// checks): a throwaway Ed25519 key made for them (trusted nowhere; its private half was not kept) and a small list
// signed with it by ssh-keygen -Y sign, in the mod list's namespace and, to be refused, in the update's; and an older
// list (a lower serial), validly signed, to be refused as a rollback.
#ifndef B3LAUNCHER_GETMODS_TESTLIST_H
#define B3LAUNCHER_GETMODS_TESTLIST_H

namespace b3launcher::getmods::testlist {

inline constexpr const char* kKey = "ssh-ed25519 AAAAC3NzaC1lZDI1NTE5AAAAII3p2pWAajcfIw51d5LXkUjFkptOydijxO06ENWgAmEq b3 mod list test key (not trusted)";
inline constexpr const char* kList =
    "[catalogue]\nformat = 1\nserial = 999999\n[mod]\nid = signed-check\nname = Signed check\nversion = 1.0\nkind = data\ngameplay = no\n";
inline constexpr const char* kListOld =
    "[catalogue]\nformat = 1\nserial = 0\n[mod]\nid = signed-check\nname = Signed check\nversion = 0.9\nkind = data\ngameplay = no\n";
// ssh-keygen -Y sign -n burnout3-native-mods
inline constexpr const char* kSig =
    "-----BEGIN SSH SIGNATURE-----\n"
    "U1NIU0lHAAAAAQAAADMAAAALc3NoLWVkMjU1MTkAAAAgjenalYBqNx8jDnV3kteRSMWSm0\n"
    "7J2KPE7ToQ1aACYSoAAAAUYnVybm91dDMtbmF0aXZlLW1vZHMAAAAAAAAABnNoYTUxMgAA\n"
    "AFMAAAALc3NoLWVkMjU1MTkAAABANlvT0b9aXvV1fU32uc3e0BhcZ5hVZBHWuN8t4os+v5\n"
    "kR3hgtFfg5sPZkHAEG0sxQsi4VEn2A9Z9C1g527Cq/Cg==\n"
    "-----END SSH SIGNATURE-----\n";
// kListOld, ssh-keygen -Y sign -n burnout3-native-mods: valid, but older
inline constexpr const char* kSigOld =
    "-----BEGIN SSH SIGNATURE-----\n"
    "U1NIU0lHAAAAAQAAADMAAAALc3NoLWVkMjU1MTkAAAAgjenalYBqNx8jDnV3kteRSMWSm0\n"
    "7J2KPE7ToQ1aACYSoAAAAUYnVybm91dDMtbmF0aXZlLW1vZHMAAAAAAAAABnNoYTUxMgAA\n"
    "AFMAAAALc3NoLWVkMjU1MTkAAABAG1hce3bKqqEOVyjDAEeAMSKEn4I97cUMdc0i2ybthY\n"
    "hn/d7j5mCb0BuU5TUkv6DvfDMkln+UjwTnHW4sVjCqDA==\n"
    "-----END SSH SIGNATURE-----\n";
// the same list signed in the one-click update's namespace (burnout3-native-update): not a list signature
inline constexpr const char* kSigUpdateNamespace =
    "-----BEGIN SSH SIGNATURE-----\n"
    "U1NIU0lHAAAAAQAAADMAAAALc3NoLWVkMjU1MTkAAAAgjenalYBqNx8jDnV3kteRSMWSm0\n"
    "7J2KPE7ToQ1aACYSoAAAAWYnVybm91dDMtbmF0aXZlLXVwZGF0ZQAAAAAAAAAGc2hhNTEy\n"
    "AAAAUwAAAAtzc2gtZWQyNTUxOQAAAECJTaS/QNlfXVutuRTkd1x767bkHetRvlHe93YJcp\n"
    "mdyuNHYoDnxWQeftRjo4qpqdpPc/RB+/va1JGmi6qQVdkF\n"
    "-----END SSH SIGNATURE-----\n";

}  // namespace b3launcher::getmods::testlist

#endif
