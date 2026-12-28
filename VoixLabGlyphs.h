#pragma once
// VoixLab | Geometrie 24 x 24. C++17. Voir 02-Direction-artistique.md.
namespace voixlab_art
{
enum class Id {
    iMic,
    iMicOff,
    iMute,
    iVol,
    iStop,
    iPlay,
    iListen,
    iWand,
    iGrid,
    iKeys,
    iGear,
    iSearch,
    iChev,
    iRight,
    iLeft,
    iPlus,
    iClose,
    iCheck,
    iStar,
    iDots,
    iLevel,
    iNoise,
    iSliders,
    iPop,
    iCompact,
    iExpand,
    iGame,
    iAddVoice,
    iSave,
    iCompare,
    iReset,
    iRecord,
    iFolder,
    iList,
    iClock,
    iLoop,
    iShuffle,
    iLock,
    iPause,
    iFwd,
    iHistory,
    iDrag,
    iTrend,
    iCopy,
    iExport,
    iImport,
    iInfo,
    iWarning,
    iEye,
    iArchive,
    iPalette,
    iChain,
    iPin,
    iCloud,
    iLight,
    iLag,
    iWalkie,
    iRobot,
    iDemon,
    iTune,
    iRoom,
    iWater,
    iTape,
    iMulti,
    iEmpty,
    iScreen,
    iSpark,
    iTimer,
    iFolderPlus
};
constexpr bool useFill(Id id) noexcept
{
    switch (id) {
        case Id::iPlay:
        case Id::iStop:
        case Id::iDots:
        case Id::iDrag:
        case Id::iPause:
        case Id::iFwd:
            return true;
        default: return false;
    }
}
constexpr float strokeWidth = 1.8f;
// Pass an empty juce::Path (or another path type with a matching API).
template <class Path> inline void append(Path& target, Id id)
{
    switch (id) {
        case Id::iMic:
            target.startNewSubPath(12.00000f, 2.00000f);
            target.lineTo(12.00000f, 2.00000f);
            target.quadraticTo(15.00000f, 2.00000f, 15.00000f, 5.00000f);
            target.lineTo(15.00000f, 11.00000f);
            target.quadraticTo(15.00000f, 14.00000f, 12.00000f, 14.00000f);
            target.lineTo(12.00000f, 14.00000f);
            target.quadraticTo(9.00000f, 14.00000f, 9.00000f, 11.00000f);
            target.lineTo(9.00000f, 5.00000f);
            target.quadraticTo(9.00000f, 2.00000f, 12.00000f, 2.00000f);
            target.closeSubPath();
            target.startNewSubPath(5.00000f, 10.00000f);
            target.quadraticTo(5.00000f, 17.00000f, 12.00000f, 17.00000f);
            target.quadraticTo(19.00000f, 17.00000f, 19.00000f, 10.00000f);
            target.startNewSubPath(12.00000f, 17.00000f);
            target.lineTo(12.00000f, 21.00000f);
            target.startNewSubPath(9.00000f, 21.00000f);
            target.lineTo(15.00000f, 21.00000f);
            break;
        case Id::iMicOff:
            target.startNewSubPath(10.00000f, 4.00000f);
            target.cubicTo(11.00000f, 1.00000f, 15.00000f, 2.00000f, 15.00000f, 5.00000f);
            target.lineTo(15.00000f, 10.00000f);
            target.startNewSubPath(9.00000f, 9.00000f);
            target.lineTo(9.00000f, 11.00000f);
            target.quadraticTo(9.00000f, 15.00000f, 13.00000f, 14.00000f);
            target.startNewSubPath(5.00000f, 10.00000f);
            target.quadraticTo(5.00000f, 17.00000f, 12.00000f, 17.00000f);
            target.quadraticTo(15.00000f, 17.00000f, 16.30000f, 16.30000f);
            target.startNewSubPath(19.00000f, 10.00000f);
            target.lineTo(18.60000f, 13.00000f);
            target.startNewSubPath(12.00000f, 17.00000f);
            target.lineTo(12.00000f, 21.00000f);
            target.startNewSubPath(9.00000f, 21.00000f);
            target.lineTo(15.00000f, 21.00000f);
            target.startNewSubPath(3.00000f, 3.00000f);
            target.lineTo(21.00000f, 21.00000f);
            break;
        case Id::iMute:
            target.startNewSubPath(3.00000f, 9.00000f);
            target.lineTo(7.00000f, 9.00000f);
            target.lineTo(12.00000f, 5.00000f);
            target.lineTo(12.00000f, 19.00000f);
            target.lineTo(7.00000f, 15.00000f);
            target.lineTo(3.00000f, 15.00000f);
            target.closeSubPath();
            target.startNewSubPath(16.00000f, 10.00000f);
            target.lineTo(21.00000f, 15.00000f);
            target.startNewSubPath(21.00000f, 10.00000f);
            target.lineTo(16.00000f, 15.00000f);
            break;
        case Id::iVol:
            target.startNewSubPath(3.00000f, 9.00000f);
            target.lineTo(7.00000f, 9.00000f);
            target.lineTo(12.00000f, 5.00000f);
            target.lineTo(12.00000f, 19.00000f);
            target.lineTo(7.00000f, 15.00000f);
            target.lineTo(3.00000f, 15.00000f);
            target.closeSubPath();
            target.startNewSubPath(15.50000f, 9.00000f);
            target.quadraticTo(19.00000f, 12.00000f, 15.50000f, 15.00000f);
            target.startNewSubPath(18.50000f, 6.00000f);
            target.quadraticTo(25.00000f, 12.00000f, 18.50000f, 18.00000f);
            break;
        case Id::iStop:
            target.startNewSubPath(7.00000f, 5.00000f);
            target.lineTo(17.00000f, 5.00000f);
            target.quadraticTo(19.00000f, 5.00000f, 19.00000f, 7.00000f);
            target.lineTo(19.00000f, 17.00000f);
            target.quadraticTo(19.00000f, 19.00000f, 17.00000f, 19.00000f);
            target.lineTo(7.00000f, 19.00000f);
            target.quadraticTo(5.00000f, 19.00000f, 5.00000f, 17.00000f);
            target.lineTo(5.00000f, 7.00000f);
            target.quadraticTo(5.00000f, 5.00000f, 7.00000f, 5.00000f);
            target.closeSubPath();
            break;
        case Id::iPlay:
            target.startNewSubPath(6.00000f, 4.00000f);
            target.quadraticTo(6.00000f, 2.00000f, 8.00000f, 3.50000f);
            target.lineTo(20.00000f, 11.00000f);
            target.quadraticTo(21.50000f, 12.00000f, 20.00000f, 13.00000f);
            target.lineTo(8.00000f, 20.50000f);
            target.quadraticTo(6.00000f, 22.00000f, 6.00000f, 20.00000f);
            target.closeSubPath();
            break;
        case Id::iListen:
            target.startNewSubPath(3.00000f, 15.00000f);
            target.lineTo(3.00000f, 11.00000f);
            target.cubicTo(3.00000f, 0.00000f, 21.00000f, 0.00000f, 21.00000f, 11.00000f);
            target.lineTo(21.00000f, 15.00000f);
            target.startNewSubPath(5.00000f, 12.00000f);
            target.lineTo(5.80000f, 12.00000f);
            target.quadraticTo(7.80000f, 12.00000f, 7.80000f, 14.00000f);
            target.lineTo(7.80000f, 18.00000f);
            target.quadraticTo(7.80000f, 20.00000f, 5.80000f, 20.00000f);
            target.lineTo(5.00000f, 20.00000f);
            target.quadraticTo(3.00000f, 20.00000f, 3.00000f, 18.00000f);
            target.lineTo(3.00000f, 14.00000f);
            target.quadraticTo(3.00000f, 12.00000f, 5.00000f, 12.00000f);
            target.closeSubPath();
            target.startNewSubPath(18.20000f, 12.00000f);
            target.lineTo(19.00000f, 12.00000f);
            target.quadraticTo(21.00000f, 12.00000f, 21.00000f, 14.00000f);
            target.lineTo(21.00000f, 18.00000f);
            target.quadraticTo(21.00000f, 20.00000f, 19.00000f, 20.00000f);
            target.lineTo(18.20000f, 20.00000f);
            target.quadraticTo(16.20000f, 20.00000f, 16.20000f, 18.00000f);
            target.lineTo(16.20000f, 14.00000f);
            target.quadraticTo(16.20000f, 12.00000f, 18.20000f, 12.00000f);
            target.closeSubPath();
            break;
        case Id::iWand:
            target.startNewSubPath(3.00000f, 18.00000f);
            target.lineTo(15.00000f, 6.00000f);
            target.lineTo(18.00000f, 9.00000f);
            target.lineTo(6.00000f, 21.00000f);
            target.closeSubPath();
            target.startNewSubPath(12.00000f, 9.00000f);
            target.lineTo(15.00000f, 12.00000f);
            target.startNewSubPath(18.00000f, 2.00000f);
            target.lineTo(18.00000f, 4.00000f);
            target.startNewSubPath(20.00000f, 6.00000f);
            target.lineTo(22.00000f, 6.00000f);
            target.startNewSubPath(7.00000f, 3.00000f);
            target.lineTo(7.00000f, 7.00000f);
            target.startNewSubPath(5.00000f, 5.00000f);
            target.lineTo(9.00000f, 5.00000f);
            target.startNewSubPath(17.00000f, 15.00000f);
            target.lineTo(17.00000f, 19.00000f);
            target.startNewSubPath(15.00000f, 17.00000f);
            target.lineTo(19.00000f, 17.00000f);
            break;
        case Id::iGrid:
            target.startNewSubPath(4.40000f, 3.00000f);
            target.lineTo(8.60000f, 3.00000f);
            target.quadraticTo(10.00000f, 3.00000f, 10.00000f, 4.40000f);
            target.lineTo(10.00000f, 8.60000f);
            target.quadraticTo(10.00000f, 10.00000f, 8.60000f, 10.00000f);
            target.lineTo(4.40000f, 10.00000f);
            target.quadraticTo(3.00000f, 10.00000f, 3.00000f, 8.60000f);
            target.lineTo(3.00000f, 4.40000f);
            target.quadraticTo(3.00000f, 3.00000f, 4.40000f, 3.00000f);
            target.closeSubPath();
            target.startNewSubPath(15.40000f, 3.00000f);
            target.lineTo(19.60000f, 3.00000f);
            target.quadraticTo(21.00000f, 3.00000f, 21.00000f, 4.40000f);
            target.lineTo(21.00000f, 8.60000f);
            target.quadraticTo(21.00000f, 10.00000f, 19.60000f, 10.00000f);
            target.lineTo(15.40000f, 10.00000f);
            target.quadraticTo(14.00000f, 10.00000f, 14.00000f, 8.60000f);
            target.lineTo(14.00000f, 4.40000f);
            target.quadraticTo(14.00000f, 3.00000f, 15.40000f, 3.00000f);
            target.closeSubPath();
            target.startNewSubPath(4.40000f, 14.00000f);
            target.lineTo(8.60000f, 14.00000f);
            target.quadraticTo(10.00000f, 14.00000f, 10.00000f, 15.40000f);
            target.lineTo(10.00000f, 19.60000f);
            target.quadraticTo(10.00000f, 21.00000f, 8.60000f, 21.00000f);
            target.lineTo(4.40000f, 21.00000f);
            target.quadraticTo(3.00000f, 21.00000f, 3.00000f, 19.60000f);
            target.lineTo(3.00000f, 15.40000f);
            target.quadraticTo(3.00000f, 14.00000f, 4.40000f, 14.00000f);
            target.closeSubPath();
            target.startNewSubPath(15.40000f, 14.00000f);
            target.lineTo(19.60000f, 14.00000f);
            target.quadraticTo(21.00000f, 14.00000f, 21.00000f, 15.40000f);
            target.lineTo(21.00000f, 19.60000f);
            target.quadraticTo(21.00000f, 21.00000f, 19.60000f, 21.00000f);
            target.lineTo(15.40000f, 21.00000f);
            target.quadraticTo(14.00000f, 21.00000f, 14.00000f, 19.60000f);
            target.lineTo(14.00000f, 15.40000f);
            target.quadraticTo(14.00000f, 14.00000f, 15.40000f, 14.00000f);
            target.closeSubPath();
            break;
        case Id::iKeys:
            target.startNewSubPath(4.00000f, 5.00000f);
            target.lineTo(20.00000f, 5.00000f);
            target.quadraticTo(22.00000f, 5.00000f, 22.00000f, 7.00000f);
            target.lineTo(22.00000f, 17.00000f);
            target.quadraticTo(22.00000f, 19.00000f, 20.00000f, 19.00000f);
            target.lineTo(4.00000f, 19.00000f);
            target.quadraticTo(2.00000f, 19.00000f, 2.00000f, 17.00000f);
            target.lineTo(2.00000f, 7.00000f);
            target.quadraticTo(2.00000f, 5.00000f, 4.00000f, 5.00000f);
            target.closeSubPath();
            target.startNewSubPath(6.00000f, 9.00000f);
            target.lineTo(6.40000f, 9.00000f);
            target.startNewSubPath(10.00000f, 9.00000f);
            target.lineTo(10.40000f, 9.00000f);
            target.startNewSubPath(14.00000f, 9.00000f);
            target.lineTo(14.40000f, 9.00000f);
            target.startNewSubPath(18.00000f, 9.00000f);
            target.lineTo(18.40000f, 9.00000f);
            target.startNewSubPath(6.00000f, 12.00000f);
            target.lineTo(6.40000f, 12.00000f);
            target.startNewSubPath(10.00000f, 12.00000f);
            target.lineTo(10.40000f, 12.00000f);
            target.startNewSubPath(14.00000f, 12.00000f);
            target.lineTo(14.40000f, 12.00000f);
            target.startNewSubPath(18.00000f, 12.00000f);
            target.lineTo(18.40000f, 12.00000f);
            target.startNewSubPath(8.00000f, 15.00000f);
            target.lineTo(16.00000f, 15.00000f);
            break;
        case Id::iGear:
            target.startNewSubPath(10.00000f, 2.00000f);
            target.lineTo(14.00000f, 2.00000f);
            target.lineTo(15.00000f, 5.00000f);
            target.lineTo(18.00000f, 5.00000f);
            target.lineTo(20.80000f, 8.00000f);
            target.lineTo(19.30000f, 11.00000f);
            target.lineTo(21.80000f, 13.00000f);
            target.lineTo(20.30000f, 17.00000f);
            target.lineTo(17.20000f, 17.50000f);
            target.lineTo(16.00000f, 20.80000f);
            target.lineTo(12.50000f, 22.00000f);
            target.lineTo(10.00000f, 19.50000f);
            target.lineTo(7.00000f, 20.00000f);
            target.lineTo(4.50000f, 17.00000f);
            target.lineTo(5.20000f, 14.00000f);
            target.lineTo(2.00000f, 12.50000f);
            target.lineTo(3.00000f, 8.50000f);
            target.lineTo(6.00000f, 7.50000f);
            target.lineTo(7.00000f, 4.80000f);
            target.lineTo(9.00000f, 4.60000f);
            target.closeSubPath();
            target.startNewSubPath(8.45000f, 12.00000f);
            target.cubicTo(8.45000f, 10.03900f, 10.03900f, 8.45000f, 12.00000f, 8.45000f);
            target.cubicTo(13.96100f, 8.45000f, 15.55000f, 10.03900f, 15.55000f, 12.00000f);
            target.cubicTo(15.55000f, 13.96100f, 13.96100f, 15.55000f, 12.00000f, 15.55000f);
            target.cubicTo(10.03900f, 15.55000f, 8.45000f, 13.96100f, 8.45000f, 12.00000f);
            target.closeSubPath();
            break;
        case Id::iSearch:
            target.startNewSubPath(3.20000f, 10.00000f);
            target.cubicTo(3.20000f, 6.24400f, 6.24400f, 3.20000f, 10.00000f, 3.20000f);
            target.cubicTo(13.75600f, 3.20000f, 16.80000f, 6.24400f, 16.80000f, 10.00000f);
            target.cubicTo(16.80000f, 13.75600f, 13.75600f, 16.80000f, 10.00000f, 16.80000f);
            target.cubicTo(6.24400f, 16.80000f, 3.20000f, 13.75600f, 3.20000f, 10.00000f);
            target.closeSubPath();
            target.startNewSubPath(15.40000f, 15.40000f);
            target.lineTo(21.00000f, 21.00000f);
            break;
        case Id::iChev:
            target.startNewSubPath(6.00000f, 9.00000f);
            target.lineTo(12.00000f, 15.00000f);
            target.lineTo(18.00000f, 9.00000f);
            break;
        case Id::iRight:
            target.startNewSubPath(9.00000f, 6.00000f);
            target.lineTo(15.00000f, 12.00000f);
            target.lineTo(9.00000f, 18.00000f);
            break;
        case Id::iLeft:
            target.startNewSubPath(15.00000f, 6.00000f);
            target.lineTo(9.00000f, 12.00000f);
            target.lineTo(15.00000f, 18.00000f);
            break;
        case Id::iPlus:
            target.startNewSubPath(4.00000f, 12.00000f);
            target.lineTo(20.00000f, 12.00000f);
            target.startNewSubPath(12.00000f, 4.00000f);
            target.lineTo(12.00000f, 20.00000f);
            break;
        case Id::iClose:
            target.startNewSubPath(5.00000f, 5.00000f);
            target.lineTo(19.00000f, 19.00000f);
            target.startNewSubPath(5.00000f, 19.00000f);
            target.lineTo(19.00000f, 5.00000f);
            break;
        case Id::iCheck:
            target.startNewSubPath(4.00000f, 12.00000f);
            target.lineTo(9.00000f, 17.00000f);
            target.lineTo(20.00000f, 6.00000f);
            break;
        case Id::iStar:
            target.startNewSubPath(12.00000f, 2.40000f);
            target.lineTo(15.00000f, 8.50000f);
            target.lineTo(21.80000f, 9.50000f);
            target.lineTo(16.90000f, 14.20000f);
            target.lineTo(18.10000f, 21.00000f);
            target.lineTo(12.00000f, 17.80000f);
            target.lineTo(5.90000f, 21.00000f);
            target.lineTo(7.10000f, 14.20000f);
            target.lineTo(2.20000f, 9.50000f);
            target.lineTo(9.00000f, 8.50000f);
            target.closeSubPath();
            break;
        case Id::iDots:
            target.startNewSubPath(3.40000f, 12.00000f);
            target.cubicTo(3.40000f, 11.11600f, 4.11600f, 10.40000f, 5.00000f, 10.40000f);
            target.cubicTo(5.88400f, 10.40000f, 6.60000f, 11.11600f, 6.60000f, 12.00000f);
            target.cubicTo(6.60000f, 12.88400f, 5.88400f, 13.60000f, 5.00000f, 13.60000f);
            target.cubicTo(4.11600f, 13.60000f, 3.40000f, 12.88400f, 3.40000f, 12.00000f);
            target.closeSubPath();
            target.startNewSubPath(10.40000f, 12.00000f);
            target.cubicTo(10.40000f, 11.11600f, 11.11600f, 10.40000f, 12.00000f, 10.40000f);
            target.cubicTo(12.88400f, 10.40000f, 13.60000f, 11.11600f, 13.60000f, 12.00000f);
            target.cubicTo(13.60000f, 12.88400f, 12.88400f, 13.60000f, 12.00000f, 13.60000f);
            target.cubicTo(11.11600f, 13.60000f, 10.40000f, 12.88400f, 10.40000f, 12.00000f);
            target.closeSubPath();
            target.startNewSubPath(17.40000f, 12.00000f);
            target.cubicTo(17.40000f, 11.11600f, 18.11600f, 10.40000f, 19.00000f, 10.40000f);
            target.cubicTo(19.88400f, 10.40000f, 20.60000f, 11.11600f, 20.60000f, 12.00000f);
            target.cubicTo(20.60000f, 12.88400f, 19.88400f, 13.60000f, 19.00000f, 13.60000f);
            target.cubicTo(18.11600f, 13.60000f, 17.40000f, 12.88400f, 17.40000f, 12.00000f);
            target.closeSubPath();
            break;
        case Id::iLevel:
            target.startNewSubPath(4.00000f, 15.00000f);
            target.lineTo(4.00000f, 9.00000f);
            target.startNewSubPath(8.00000f, 18.00000f);
            target.lineTo(8.00000f, 6.00000f);
            target.startNewSubPath(12.00000f, 22.00000f);
            target.lineTo(12.00000f, 2.00000f);
            target.startNewSubPath(16.00000f, 15.00000f);
            target.lineTo(16.00000f, 9.00000f);
            target.startNewSubPath(20.00000f, 17.00000f);
            target.lineTo(20.00000f, 7.00000f);
            break;
        case Id::iNoise:
            target.startNewSubPath(2.00000f, 12.00000f);
            target.lineTo(5.00000f, 12.00000f);
            target.lineTo(7.00000f, 4.00000f);
            target.lineTo(10.00000f, 20.00000f);
            target.lineTo(13.00000f, 9.00000f);
            target.lineTo(15.00000f, 14.00000f);
            target.lineTo(17.00000f, 12.00000f);
            target.lineTo(22.00000f, 12.00000f);
            break;
        case Id::iSliders:
            target.startNewSubPath(5.00000f, 3.00000f);
            target.lineTo(5.00000f, 7.00000f);
            target.startNewSubPath(5.00000f, 13.00000f);
            target.lineTo(5.00000f, 21.00000f);
            target.startNewSubPath(12.00000f, 3.00000f);
            target.lineTo(12.00000f, 13.00000f);
            target.startNewSubPath(12.00000f, 19.00000f);
            target.lineTo(12.00000f, 21.00000f);
            target.startNewSubPath(19.00000f, 3.00000f);
            target.lineTo(19.00000f, 5.00000f);
            target.startNewSubPath(19.00000f, 11.00000f);
            target.lineTo(19.00000f, 21.00000f);
            target.startNewSubPath(2.60000f, 10.00000f);
            target.cubicTo(2.60000f, 8.67500f, 3.67500f, 7.60000f, 5.00000f, 7.60000f);
            target.cubicTo(6.32500f, 7.60000f, 7.40000f, 8.67500f, 7.40000f, 10.00000f);
            target.cubicTo(7.40000f, 11.32500f, 6.32500f, 12.40000f, 5.00000f, 12.40000f);
            target.cubicTo(3.67500f, 12.40000f, 2.60000f, 11.32500f, 2.60000f, 10.00000f);
            target.closeSubPath();
            target.startNewSubPath(9.60000f, 16.00000f);
            target.cubicTo(9.60000f, 14.67500f, 10.67500f, 13.60000f, 12.00000f, 13.60000f);
            target.cubicTo(13.32500f, 13.60000f, 14.40000f, 14.67500f, 14.40000f, 16.00000f);
            target.cubicTo(14.40000f, 17.32500f, 13.32500f, 18.40000f, 12.00000f, 18.40000f);
            target.cubicTo(10.67500f, 18.40000f, 9.60000f, 17.32500f, 9.60000f, 16.00000f);
            target.closeSubPath();
            target.startNewSubPath(16.60000f, 8.00000f);
            target.cubicTo(16.60000f, 6.67500f, 17.67500f, 5.60000f, 19.00000f, 5.60000f);
            target.cubicTo(20.32500f, 5.60000f, 21.40000f, 6.67500f, 21.40000f, 8.00000f);
            target.cubicTo(21.40000f, 9.32500f, 20.32500f, 10.40000f, 19.00000f, 10.40000f);
            target.cubicTo(17.67500f, 10.40000f, 16.60000f, 9.32500f, 16.60000f, 8.00000f);
            target.closeSubPath();
            break;
        case Id::iPop:
            target.startNewSubPath(4.00000f, 4.00000f);
            target.lineTo(20.00000f, 4.00000f);
            target.quadraticTo(22.00000f, 4.00000f, 22.00000f, 6.00000f);
            target.lineTo(22.00000f, 18.00000f);
            target.quadraticTo(22.00000f, 20.00000f, 20.00000f, 20.00000f);
            target.lineTo(4.00000f, 20.00000f);
            target.quadraticTo(2.00000f, 20.00000f, 2.00000f, 18.00000f);
            target.lineTo(2.00000f, 6.00000f);
            target.quadraticTo(2.00000f, 4.00000f, 4.00000f, 4.00000f);
            target.closeSubPath();
            target.startNewSubPath(12.00000f, 10.00000f);
            target.lineTo(18.00000f, 10.00000f);
            target.quadraticTo(19.00000f, 10.00000f, 19.00000f, 11.00000f);
            target.lineTo(19.00000f, 16.00000f);
            target.quadraticTo(19.00000f, 17.00000f, 18.00000f, 17.00000f);
            target.lineTo(12.00000f, 17.00000f);
            target.quadraticTo(11.00000f, 17.00000f, 11.00000f, 16.00000f);
            target.lineTo(11.00000f, 11.00000f);
            target.quadraticTo(11.00000f, 10.00000f, 12.00000f, 10.00000f);
            target.closeSubPath();
            break;
        case Id::iCompact:
            target.startNewSubPath(4.00000f, 9.00000f);
            target.lineTo(9.00000f, 9.00000f);
            target.lineTo(9.00000f, 4.00000f);
            target.startNewSubPath(15.00000f, 4.00000f);
            target.lineTo(15.00000f, 9.00000f);
            target.lineTo(20.00000f, 9.00000f);
            target.startNewSubPath(4.00000f, 15.00000f);
            target.lineTo(9.00000f, 15.00000f);
            target.lineTo(9.00000f, 20.00000f);
            target.startNewSubPath(20.00000f, 15.00000f);
            target.lineTo(15.00000f, 15.00000f);
            target.lineTo(15.00000f, 20.00000f);
            break;
        case Id::iExpand:
            target.startNewSubPath(3.00000f, 9.00000f);
            target.lineTo(3.00000f, 3.00000f);
            target.lineTo(9.00000f, 3.00000f);
            target.startNewSubPath(15.00000f, 3.00000f);
            target.lineTo(21.00000f, 3.00000f);
            target.lineTo(21.00000f, 9.00000f);
            target.startNewSubPath(3.00000f, 15.00000f);
            target.lineTo(3.00000f, 21.00000f);
            target.lineTo(9.00000f, 21.00000f);
            target.startNewSubPath(21.00000f, 15.00000f);
            target.lineTo(21.00000f, 21.00000f);
            target.lineTo(15.00000f, 21.00000f);
            break;
        case Id::iGame:
            target.startNewSubPath(9.00000f, 6.00000f);
            target.quadraticTo(5.00000f, 4.00000f, 4.00000f, 9.00000f);
            target.lineTo(2.50000f, 16.00000f);
            target.quadraticTo(2.00000f, 20.00000f, 5.30000f, 19.00000f);
            target.lineTo(9.00000f, 15.00000f);
            target.lineTo(15.00000f, 15.00000f);
            target.lineTo(18.70000f, 19.00000f);
            target.quadraticTo(22.00000f, 20.00000f, 21.50000f, 16.00000f);
            target.lineTo(20.00000f, 9.00000f);
            target.quadraticTo(19.00000f, 4.00000f, 15.00000f, 6.00000f);
            target.closeSubPath();
            target.startNewSubPath(6.00000f, 10.50000f);
            target.lineTo(10.00000f, 10.50000f);
            target.startNewSubPath(8.00000f, 8.50000f);
            target.lineTo(8.00000f, 12.50000f);
            target.startNewSubPath(15.00000f, 11.50000f);
            target.lineTo(15.20000f, 11.50000f);
            target.startNewSubPath(17.40000f, 9.40000f);
            target.lineTo(17.60000f, 9.40000f);
            break;
        case Id::iAddVoice:
            target.startNewSubPath(5.00000f, 21.00000f);
            target.lineTo(5.00000f, 5.00000f);
            target.quadraticTo(5.00000f, 3.00000f, 7.00000f, 3.00000f);
            target.lineTo(17.00000f, 3.00000f);
            target.quadraticTo(19.00000f, 3.00000f, 19.00000f, 5.00000f);
            target.lineTo(19.00000f, 21.00000f);
            target.lineTo(12.00000f, 17.00000f);
            target.closeSubPath();
            target.startNewSubPath(9.00000f, 9.00000f);
            target.lineTo(15.00000f, 9.00000f);
            target.startNewSubPath(12.00000f, 6.00000f);
            target.lineTo(12.00000f, 12.00000f);
            break;
        case Id::iSave:
            target.startNewSubPath(4.00000f, 21.00000f);
            target.lineTo(4.00000f, 4.00000f);
            target.quadraticTo(4.00000f, 3.00000f, 5.00000f, 3.00000f);
            target.lineTo(19.00000f, 3.00000f);
            target.quadraticTo(20.00000f, 3.00000f, 20.00000f, 4.00000f);
            target.lineTo(20.00000f, 21.00000f);
            target.lineTo(12.00000f, 17.00000f);
            target.closeSubPath();
            break;
        case Id::iCompare:
            target.startNewSubPath(12.00000f, 2.00000f);
            target.lineTo(12.00000f, 22.00000f);
            target.startNewSubPath(3.00000f, 10.00000f);
            target.lineTo(3.00000f, 14.00000f);
            target.startNewSubPath(6.00000f, 7.00000f);
            target.lineTo(6.00000f, 17.00000f);
            target.startNewSubPath(9.00000f, 9.00000f);
            target.lineTo(9.00000f, 15.00000f);
            target.startNewSubPath(15.00000f, 8.00000f);
            target.lineTo(15.00000f, 16.00000f);
            target.startNewSubPath(18.00000f, 5.00000f);
            target.lineTo(18.00000f, 19.00000f);
            target.startNewSubPath(21.00000f, 10.00000f);
            target.lineTo(21.00000f, 14.00000f);
            break;
        case Id::iReset:
            target.startNewSubPath(4.00000f, 10.00000f);
            target.cubicTo(6.00000f, -1.00000f, 22.00000f, 1.00000f, 21.00000f, 13.00000f);
            target.cubicTo(20.50000f, 22.00000f, 8.00000f, 24.00000f, 4.00000f, 16.00000f);
            target.startNewSubPath(3.00000f, 5.00000f);
            target.lineTo(3.00000f, 10.00000f);
            target.lineTo(8.00000f, 10.00000f);
            break;
        case Id::iRecord:
            target.startNewSubPath(3.00000f, 12.00000f);
            target.cubicTo(3.00000f, 7.02900f, 7.02900f, 3.00000f, 12.00000f, 3.00000f);
            target.cubicTo(16.97100f, 3.00000f, 21.00000f, 7.02900f, 21.00000f, 12.00000f);
            target.cubicTo(21.00000f, 16.97100f, 16.97100f, 21.00000f, 12.00000f, 21.00000f);
            target.cubicTo(7.02900f, 21.00000f, 3.00000f, 16.97100f, 3.00000f, 12.00000f);
            target.closeSubPath();
            target.startNewSubPath(8.00000f, 12.00000f);
            target.cubicTo(8.00000f, 9.79100f, 9.79100f, 8.00000f, 12.00000f, 8.00000f);
            target.cubicTo(14.20900f, 8.00000f, 16.00000f, 9.79100f, 16.00000f, 12.00000f);
            target.cubicTo(16.00000f, 14.20900f, 14.20900f, 16.00000f, 12.00000f, 16.00000f);
            target.cubicTo(9.79100f, 16.00000f, 8.00000f, 14.20900f, 8.00000f, 12.00000f);
            target.closeSubPath();
            break;
        case Id::iFolder:
            target.startNewSubPath(2.50000f, 6.00000f);
            target.quadraticTo(2.50000f, 4.00000f, 5.00000f, 4.00000f);
            target.lineTo(9.00000f, 4.00000f);
            target.lineTo(11.00000f, 7.00000f);
            target.lineTo(20.00000f, 7.00000f);
            target.quadraticTo(22.00000f, 7.00000f, 22.00000f, 9.00000f);
            target.lineTo(22.00000f, 18.00000f);
            target.quadraticTo(22.00000f, 20.00000f, 20.00000f, 20.00000f);
            target.lineTo(5.00000f, 20.00000f);
            target.quadraticTo(2.50000f, 20.00000f, 2.50000f, 18.00000f);
            target.closeSubPath();
            break;
        case Id::iList:
            target.startNewSubPath(3.00000f, 5.00000f);
            target.lineTo(20.00000f, 5.00000f);
            target.startNewSubPath(3.00000f, 11.00000f);
            target.lineTo(12.00000f, 11.00000f);
            target.startNewSubPath(3.00000f, 17.00000f);
            target.lineTo(10.00000f, 17.00000f);
            target.startNewSubPath(16.00000f, 10.00000f);
            target.lineTo(22.00000f, 14.50000f);
            target.lineTo(16.00000f, 19.00000f);
            target.closeSubPath();
            break;
        case Id::iClock:
            target.startNewSubPath(3.00000f, 12.00000f);
            target.cubicTo(3.00000f, 7.02900f, 7.02900f, 3.00000f, 12.00000f, 3.00000f);
            target.cubicTo(16.97100f, 3.00000f, 21.00000f, 7.02900f, 21.00000f, 12.00000f);
            target.cubicTo(21.00000f, 16.97100f, 16.97100f, 21.00000f, 12.00000f, 21.00000f);
            target.cubicTo(7.02900f, 21.00000f, 3.00000f, 16.97100f, 3.00000f, 12.00000f);
            target.closeSubPath();
            target.startNewSubPath(12.00000f, 7.00000f);
            target.lineTo(12.00000f, 12.00000f);
            target.lineTo(16.00000f, 14.00000f);
            break;
        case Id::iLoop:
            target.startNewSubPath(4.00000f, 10.00000f);
            target.quadraticTo(4.00000f, 6.00000f, 8.00000f, 6.00000f);
            target.lineTo(20.00000f, 6.00000f);
            target.startNewSubPath(16.00000f, 2.00000f);
            target.lineTo(20.00000f, 6.00000f);
            target.lineTo(16.00000f, 10.00000f);
            target.startNewSubPath(20.00000f, 14.00000f);
            target.quadraticTo(20.00000f, 18.00000f, 16.00000f, 18.00000f);
            target.lineTo(4.00000f, 18.00000f);
            target.startNewSubPath(8.00000f, 14.00000f);
            target.lineTo(4.00000f, 18.00000f);
            target.lineTo(8.00000f, 22.00000f);
            break;
        case Id::iShuffle:
            target.startNewSubPath(3.00000f, 6.00000f);
            target.lineTo(5.00000f, 6.00000f);
            target.cubicTo(11.00000f, 6.00000f, 13.00000f, 18.00000f, 18.00000f, 18.00000f);
            target.lineTo(21.00000f, 18.00000f);
            target.startNewSubPath(3.00000f, 18.00000f);
            target.lineTo(5.00000f, 18.00000f);
            target.quadraticTo(8.00000f, 18.00000f, 10.00000f, 14.00000f);
            target.startNewSubPath(14.00000f, 9.00000f);
            target.quadraticTo(16.00000f, 6.00000f, 18.00000f, 6.00000f);
            target.lineTo(21.00000f, 6.00000f);
            target.startNewSubPath(18.00000f, 3.00000f);
            target.lineTo(21.00000f, 6.00000f);
            target.lineTo(18.00000f, 9.00000f);
            target.startNewSubPath(18.00000f, 15.00000f);
            target.lineTo(21.00000f, 18.00000f);
            target.lineTo(18.00000f, 21.00000f);
            break;
        case Id::iLock:
            target.startNewSubPath(6.00000f, 10.00000f);
            target.lineTo(18.00000f, 10.00000f);
            target.quadraticTo(20.00000f, 10.00000f, 20.00000f, 12.00000f);
            target.lineTo(20.00000f, 19.00000f);
            target.quadraticTo(20.00000f, 21.00000f, 18.00000f, 21.00000f);
            target.lineTo(6.00000f, 21.00000f);
            target.quadraticTo(4.00000f, 21.00000f, 4.00000f, 19.00000f);
            target.lineTo(4.00000f, 12.00000f);
            target.quadraticTo(4.00000f, 10.00000f, 6.00000f, 10.00000f);
            target.closeSubPath();
            target.startNewSubPath(7.00000f, 10.00000f);
            target.lineTo(7.00000f, 7.00000f);
            target.cubicTo(7.00000f, 1.00000f, 17.00000f, 1.00000f, 17.00000f, 7.00000f);
            target.lineTo(17.00000f, 10.00000f);
            target.startNewSubPath(12.00000f, 14.00000f);
            target.lineTo(12.00000f, 17.00000f);
            break;
        case Id::iPause:
            target.startNewSubPath(6.00000f, 4.00000f);
            target.lineTo(10.00000f, 4.00000f);
            target.lineTo(10.00000f, 20.00000f);
            target.lineTo(6.00000f, 20.00000f);
            target.closeSubPath();
            target.startNewSubPath(14.00000f, 4.00000f);
            target.lineTo(18.00000f, 4.00000f);
            target.lineTo(18.00000f, 20.00000f);
            target.lineTo(14.00000f, 20.00000f);
            target.closeSubPath();
            break;
        case Id::iFwd:
            target.startNewSubPath(4.00000f, 5.00000f);
            target.lineTo(15.00000f, 12.00000f);
            target.lineTo(4.00000f, 19.00000f);
            target.closeSubPath();
            target.startNewSubPath(17.00000f, 5.00000f);
            target.lineTo(20.00000f, 5.00000f);
            target.lineTo(20.00000f, 19.00000f);
            target.lineTo(17.00000f, 19.00000f);
            target.closeSubPath();
            break;
        case Id::iHistory:
            target.startNewSubPath(3.00000f, 10.00000f);
            target.quadraticTo(5.00000f, 1.00000f, 14.00000f, 3.00000f);
            target.cubicTo(24.00000f, 5.00000f, 23.00000f, 19.00000f, 14.00000f, 21.00000f);
            target.quadraticTo(7.00000f, 22.00000f, 4.00000f, 16.00000f);
            target.startNewSubPath(3.00000f, 4.00000f);
            target.lineTo(3.00000f, 10.00000f);
            target.lineTo(9.00000f, 10.00000f);
            target.startNewSubPath(12.00000f, 8.00000f);
            target.lineTo(12.00000f, 12.00000f);
            target.lineTo(15.00000f, 14.00000f);
            break;
        case Id::iDrag:
            target.startNewSubPath(6.50000f, 5.00000f);
            target.cubicTo(6.50000f, 4.17200f, 7.17200f, 3.50000f, 8.00000f, 3.50000f);
            target.cubicTo(8.82800f, 3.50000f, 9.50000f, 4.17200f, 9.50000f, 5.00000f);
            target.cubicTo(9.50000f, 5.82800f, 8.82800f, 6.50000f, 8.00000f, 6.50000f);
            target.cubicTo(7.17200f, 6.50000f, 6.50000f, 5.82800f, 6.50000f, 5.00000f);
            target.closeSubPath();
            target.startNewSubPath(14.50000f, 5.00000f);
            target.cubicTo(14.50000f, 4.17200f, 15.17200f, 3.50000f, 16.00000f, 3.50000f);
            target.cubicTo(16.82800f, 3.50000f, 17.50000f, 4.17200f, 17.50000f, 5.00000f);
            target.cubicTo(17.50000f, 5.82800f, 16.82800f, 6.50000f, 16.00000f, 6.50000f);
            target.cubicTo(15.17200f, 6.50000f, 14.50000f, 5.82800f, 14.50000f, 5.00000f);
            target.closeSubPath();
            target.startNewSubPath(6.50000f, 12.00000f);
            target.cubicTo(6.50000f, 11.17200f, 7.17200f, 10.50000f, 8.00000f, 10.50000f);
            target.cubicTo(8.82800f, 10.50000f, 9.50000f, 11.17200f, 9.50000f, 12.00000f);
            target.cubicTo(9.50000f, 12.82800f, 8.82800f, 13.50000f, 8.00000f, 13.50000f);
            target.cubicTo(7.17200f, 13.50000f, 6.50000f, 12.82800f, 6.50000f, 12.00000f);
            target.closeSubPath();
            target.startNewSubPath(14.50000f, 12.00000f);
            target.cubicTo(14.50000f, 11.17200f, 15.17200f, 10.50000f, 16.00000f, 10.50000f);
            target.cubicTo(16.82800f, 10.50000f, 17.50000f, 11.17200f, 17.50000f, 12.00000f);
            target.cubicTo(17.50000f, 12.82800f, 16.82800f, 13.50000f, 16.00000f, 13.50000f);
            target.cubicTo(15.17200f, 13.50000f, 14.50000f, 12.82800f, 14.50000f, 12.00000f);
            target.closeSubPath();
            target.startNewSubPath(6.50000f, 19.00000f);
            target.cubicTo(6.50000f, 18.17200f, 7.17200f, 17.50000f, 8.00000f, 17.50000f);
            target.cubicTo(8.82800f, 17.50000f, 9.50000f, 18.17200f, 9.50000f, 19.00000f);
            target.cubicTo(9.50000f, 19.82800f, 8.82800f, 20.50000f, 8.00000f, 20.50000f);
            target.cubicTo(7.17200f, 20.50000f, 6.50000f, 19.82800f, 6.50000f, 19.00000f);
            target.closeSubPath();
            target.startNewSubPath(14.50000f, 19.00000f);
            target.cubicTo(14.50000f, 18.17200f, 15.17200f, 17.50000f, 16.00000f, 17.50000f);
            target.cubicTo(16.82800f, 17.50000f, 17.50000f, 18.17200f, 17.50000f, 19.00000f);
            target.cubicTo(17.50000f, 19.82800f, 16.82800f, 20.50000f, 16.00000f, 20.50000f);
            target.cubicTo(15.17200f, 20.50000f, 14.50000f, 19.82800f, 14.50000f, 19.00000f);
            target.closeSubPath();
            break;
        case Id::iTrend:
            target.startNewSubPath(3.00000f, 18.00000f);
            target.lineTo(10.00000f, 11.00000f);
            target.lineTo(14.00000f, 15.00000f);
            target.lineTo(21.00000f, 6.00000f);
            target.startNewSubPath(15.00000f, 6.00000f);
            target.lineTo(21.00000f, 6.00000f);
            target.lineTo(21.00000f, 12.00000f);
            break;
        case Id::iCopy:
            target.startNewSubPath(10.00000f, 8.00000f);
            target.lineTo(19.00000f, 8.00000f);
            target.quadraticTo(21.00000f, 8.00000f, 21.00000f, 10.00000f);
            target.lineTo(21.00000f, 19.00000f);
            target.quadraticTo(21.00000f, 21.00000f, 19.00000f, 21.00000f);
            target.lineTo(10.00000f, 21.00000f);
            target.quadraticTo(8.00000f, 21.00000f, 8.00000f, 19.00000f);
            target.lineTo(8.00000f, 10.00000f);
            target.quadraticTo(8.00000f, 8.00000f, 10.00000f, 8.00000f);
            target.closeSubPath();
            target.startNewSubPath(4.00000f, 15.00000f);
            target.lineTo(3.00000f, 15.00000f);
            target.lineTo(3.00000f, 5.00000f);
            target.quadraticTo(3.00000f, 3.00000f, 5.00000f, 3.00000f);
            target.lineTo(15.00000f, 3.00000f);
            target.lineTo(15.00000f, 4.00000f);
            break;
        case Id::iExport:
            target.startNewSubPath(4.00000f, 15.00000f);
            target.lineTo(4.00000f, 20.00000f);
            target.lineTo(20.00000f, 20.00000f);
            target.lineTo(20.00000f, 15.00000f);
            target.startNewSubPath(12.00000f, 15.00000f);
            target.lineTo(12.00000f, 3.00000f);
            target.startNewSubPath(7.00000f, 8.00000f);
            target.lineTo(12.00000f, 3.00000f);
            target.lineTo(17.00000f, 8.00000f);
            break;
        case Id::iImport:
            target.startNewSubPath(4.00000f, 15.00000f);
            target.lineTo(4.00000f, 20.00000f);
            target.lineTo(20.00000f, 20.00000f);
            target.lineTo(20.00000f, 15.00000f);
            target.startNewSubPath(12.00000f, 3.00000f);
            target.lineTo(12.00000f, 15.00000f);
            target.startNewSubPath(7.00000f, 10.00000f);
            target.lineTo(12.00000f, 15.00000f);
            target.lineTo(17.00000f, 10.00000f);
            break;
        case Id::iInfo:
            target.startNewSubPath(3.00000f, 12.00000f);
            target.cubicTo(3.00000f, 7.02900f, 7.02900f, 3.00000f, 12.00000f, 3.00000f);
            target.cubicTo(16.97100f, 3.00000f, 21.00000f, 7.02900f, 21.00000f, 12.00000f);
            target.cubicTo(21.00000f, 16.97100f, 16.97100f, 21.00000f, 12.00000f, 21.00000f);
            target.cubicTo(7.02900f, 21.00000f, 3.00000f, 16.97100f, 3.00000f, 12.00000f);
            target.closeSubPath();
            target.startNewSubPath(12.00000f, 11.00000f);
            target.lineTo(12.00000f, 17.00000f);
            target.startNewSubPath(12.00000f, 7.00000f);
            target.lineTo(12.00000f, 7.35000f);
            break;
        case Id::iWarning:
            target.startNewSubPath(11.00000f, 4.00000f);
            target.quadraticTo(12.00000f, 2.00000f, 13.00000f, 4.00000f);
            target.lineTo(22.00000f, 19.00000f);
            target.quadraticTo(23.00000f, 21.00000f, 21.00000f, 21.00000f);
            target.lineTo(3.00000f, 21.00000f);
            target.quadraticTo(1.00000f, 21.00000f, 2.00000f, 19.00000f);
            target.closeSubPath();
            target.startNewSubPath(12.00000f, 9.00000f);
            target.lineTo(12.00000f, 14.00000f);
            target.startNewSubPath(12.00000f, 17.00000f);
            target.lineTo(12.00000f, 17.30000f);
            break;
        case Id::iEye:
            target.startNewSubPath(2.00000f, 12.00000f);
            target.quadraticTo(12.00000f, -3.00000f, 22.00000f, 12.00000f);
            target.quadraticTo(12.00000f, 27.00000f, 2.00000f, 12.00000f);
            target.closeSubPath();
            target.startNewSubPath(8.80000f, 12.00000f);
            target.cubicTo(8.80000f, 10.23300f, 10.23300f, 8.80000f, 12.00000f, 8.80000f);
            target.cubicTo(13.76700f, 8.80000f, 15.20000f, 10.23300f, 15.20000f, 12.00000f);
            target.cubicTo(15.20000f, 13.76700f, 13.76700f, 15.20000f, 12.00000f, 15.20000f);
            target.cubicTo(10.23300f, 15.20000f, 8.80000f, 13.76700f, 8.80000f, 12.00000f);
            target.closeSubPath();
            break;
        case Id::iArchive:
            target.startNewSubPath(3.70000f, 4.00000f);
            target.lineTo(20.30000f, 4.00000f);
            target.quadraticTo(21.50000f, 4.00000f, 21.50000f, 5.20000f);
            target.lineTo(21.50000f, 7.80000f);
            target.quadraticTo(21.50000f, 9.00000f, 20.30000f, 9.00000f);
            target.lineTo(3.70000f, 9.00000f);
            target.quadraticTo(2.50000f, 9.00000f, 2.50000f, 7.80000f);
            target.lineTo(2.50000f, 5.20000f);
            target.quadraticTo(2.50000f, 4.00000f, 3.70000f, 4.00000f);
            target.closeSubPath();
            target.startNewSubPath(4.00000f, 9.00000f);
            target.lineTo(4.00000f, 19.00000f);
            target.quadraticTo(4.00000f, 21.00000f, 6.00000f, 21.00000f);
            target.lineTo(18.00000f, 21.00000f);
            target.quadraticTo(20.00000f, 21.00000f, 20.00000f, 19.00000f);
            target.lineTo(20.00000f, 9.00000f);
            target.startNewSubPath(9.00000f, 13.00000f);
            target.lineTo(15.00000f, 13.00000f);
            break;
        case Id::iPalette:
            target.startNewSubPath(19.00000f, 15.00000f);
            target.cubicTo(27.00000f, 11.00000f, 18.00000f, 1.00000f, 11.00000f, 3.00000f);
            target.cubicTo(0.00000f, 4.00000f, 0.00000f, 20.00000f, 12.00000f, 21.00000f);
            target.quadraticTo(17.00000f, 21.00000f, 15.00000f, 18.00000f);
            target.quadraticTo(13.00000f, 14.00000f, 19.00000f, 15.00000f);
            target.closeSubPath();
            target.startNewSubPath(6.00000f, 11.00000f);
            target.cubicTo(6.00000f, 10.44800f, 6.44800f, 10.00000f, 7.00000f, 10.00000f);
            target.cubicTo(7.55200f, 10.00000f, 8.00000f, 10.44800f, 8.00000f, 11.00000f);
            target.cubicTo(8.00000f, 11.55200f, 7.55200f, 12.00000f, 7.00000f, 12.00000f);
            target.cubicTo(6.44800f, 12.00000f, 6.00000f, 11.55200f, 6.00000f, 11.00000f);
            target.closeSubPath();
            target.startNewSubPath(10.00000f, 7.50000f);
            target.cubicTo(10.00000f, 6.94800f, 10.44800f, 6.50000f, 11.00000f, 6.50000f);
            target.cubicTo(11.55200f, 6.50000f, 12.00000f, 6.94800f, 12.00000f, 7.50000f);
            target.cubicTo(12.00000f, 8.05200f, 11.55200f, 8.50000f, 11.00000f, 8.50000f);
            target.cubicTo(10.44800f, 8.50000f, 10.00000f, 8.05200f, 10.00000f, 7.50000f);
            target.closeSubPath();
            target.startNewSubPath(15.00000f, 9.00000f);
            target.cubicTo(15.00000f, 8.44800f, 15.44800f, 8.00000f, 16.00000f, 8.00000f);
            target.cubicTo(16.55200f, 8.00000f, 17.00000f, 8.44800f, 17.00000f, 9.00000f);
            target.cubicTo(17.00000f, 9.55200f, 16.55200f, 10.00000f, 16.00000f, 10.00000f);
            target.cubicTo(15.44800f, 10.00000f, 15.00000f, 9.55200f, 15.00000f, 9.00000f);
            target.closeSubPath();
            break;
        case Id::iChain:
            target.startNewSubPath(9.00000f, 7.00000f);
            target.lineTo(11.00000f, 5.00000f);
            target.quadraticTo(16.00000f, 0.00000f, 20.00000f, 4.00000f);
            target.quadraticTo(24.00000f, 8.00000f, 19.00000f, 13.00000f);
            target.lineTo(17.00000f, 15.00000f);
            target.startNewSubPath(15.00000f, 17.00000f);
            target.lineTo(13.00000f, 19.00000f);
            target.quadraticTo(8.00000f, 24.00000f, 4.00000f, 20.00000f);
            target.quadraticTo(0.00000f, 16.00000f, 5.00000f, 11.00000f);
            target.lineTo(7.00000f, 9.00000f);
            target.startNewSubPath(8.00000f, 16.00000f);
            target.lineTo(16.00000f, 8.00000f);
            break;
        case Id::iPin:
            target.startNewSubPath(8.00000f, 3.00000f);
            target.lineTo(16.00000f, 3.00000f);
            target.startNewSubPath(9.00000f, 3.00000f);
            target.lineTo(8.00000f, 11.00000f);
            target.lineTo(5.00000f, 14.00000f);
            target.lineTo(5.00000f, 15.00000f);
            target.lineTo(19.00000f, 15.00000f);
            target.lineTo(19.00000f, 14.00000f);
            target.lineTo(16.00000f, 11.00000f);
            target.lineTo(15.00000f, 3.00000f);
            target.startNewSubPath(12.00000f, 15.00000f);
            target.lineTo(12.00000f, 21.00000f);
            break;
        case Id::iCloud:
            target.startNewSubPath(8.00000f, 17.00000f);
            target.lineTo(6.00000f, 17.00000f);
            target.cubicTo(0.00000f, 17.00000f, 0.00000f, 8.00000f, 7.00000f, 8.00000f);
            target.cubicTo(8.00000f, 1.00000f, 18.00000f, 2.00000f, 18.00000f, 9.00000f);
            target.cubicTo(24.00000f, 9.00000f, 23.00000f, 17.00000f, 18.00000f, 17.00000f);
            target.lineTo(16.00000f, 17.00000f);
            target.startNewSubPath(12.00000f, 13.00000f);
            target.lineTo(12.00000f, 22.00000f);
            target.startNewSubPath(9.00000f, 19.00000f);
            target.lineTo(12.00000f, 22.00000f);
            target.lineTo(15.00000f, 19.00000f);
            break;
        case Id::iLight:
            target.startNewSubPath(13.00000f, 2.00000f);
            target.lineTo(5.00000f, 13.00000f);
            target.lineTo(11.00000f, 13.00000f);
            target.lineTo(10.00000f, 22.00000f);
            target.lineTo(19.00000f, 10.00000f);
            target.lineTo(13.00000f, 10.00000f);
            target.closeSubPath();
            break;
        case Id::iLag:
            target.startNewSubPath(3.00000f, 9.00000f);
            target.quadraticTo(7.00000f, 5.00000f, 11.00000f, 6.00000f);
            target.startNewSubPath(15.00000f, 6.00000f);
            target.quadraticTo(19.00000f, 7.00000f, 21.00000f, 9.00000f);
            target.startNewSubPath(6.00000f, 13.00000f);
            target.quadraticTo(9.00000f, 10.00000f, 12.00000f, 10.00000f);
            target.startNewSubPath(9.00000f, 17.00000f);
            target.quadraticTo(12.00000f, 14.00000f, 15.00000f, 17.00000f);
            target.startNewSubPath(12.00000f, 20.00000f);
            target.lineTo(12.00000f, 20.20000f);
            target.startNewSubPath(3.00000f, 3.00000f);
            target.lineTo(21.00000f, 21.00000f);
            break;
        case Id::iWalkie:
            target.startNewSubPath(8.50000f, 7.00000f);
            target.lineTo(15.50000f, 7.00000f);
            target.quadraticTo(18.00000f, 7.00000f, 18.00000f, 9.50000f);
            target.lineTo(18.00000f, 19.50000f);
            target.quadraticTo(18.00000f, 22.00000f, 15.50000f, 22.00000f);
            target.lineTo(8.50000f, 22.00000f);
            target.quadraticTo(6.00000f, 22.00000f, 6.00000f, 19.50000f);
            target.lineTo(6.00000f, 9.50000f);
            target.quadraticTo(6.00000f, 7.00000f, 8.50000f, 7.00000f);
            target.closeSubPath();
            target.startNewSubPath(15.00000f, 7.00000f);
            target.lineTo(15.00000f, 2.00000f);
            target.startNewSubPath(9.00000f, 11.00000f);
            target.lineTo(15.00000f, 11.00000f);
            target.startNewSubPath(9.00000f, 14.00000f);
            target.lineTo(15.00000f, 14.00000f);
            target.startNewSubPath(9.00000f, 17.00000f);
            target.lineTo(12.00000f, 17.00000f);
            break;
        case Id::iRobot:
            target.startNewSubPath(7.00000f, 7.00000f);
            target.lineTo(17.00000f, 7.00000f);
            target.quadraticTo(20.00000f, 7.00000f, 20.00000f, 10.00000f);
            target.lineTo(20.00000f, 17.00000f);
            target.quadraticTo(20.00000f, 20.00000f, 17.00000f, 20.00000f);
            target.lineTo(7.00000f, 20.00000f);
            target.quadraticTo(4.00000f, 20.00000f, 4.00000f, 17.00000f);
            target.lineTo(4.00000f, 10.00000f);
            target.quadraticTo(4.00000f, 7.00000f, 7.00000f, 7.00000f);
            target.closeSubPath();
            target.startNewSubPath(12.00000f, 7.00000f);
            target.lineTo(12.00000f, 4.00000f);
            target.startNewSubPath(9.00000f, 12.00000f);
            target.lineTo(9.00000f, 13.00000f);
            target.startNewSubPath(15.00000f, 12.00000f);
            target.lineTo(15.00000f, 13.00000f);
            target.startNewSubPath(10.00000f, 16.00000f);
            target.lineTo(14.00000f, 16.00000f);
            target.startNewSubPath(2.00000f, 11.00000f);
            target.lineTo(2.00000f, 15.00000f);
            target.startNewSubPath(22.00000f, 11.00000f);
            target.lineTo(22.00000f, 15.00000f);
            target.startNewSubPath(11.00000f, 3.00000f);
            target.cubicTo(11.00000f, 2.44800f, 11.44800f, 2.00000f, 12.00000f, 2.00000f);
            target.cubicTo(12.55200f, 2.00000f, 13.00000f, 2.44800f, 13.00000f, 3.00000f);
            target.cubicTo(13.00000f, 3.55200f, 12.55200f, 4.00000f, 12.00000f, 4.00000f);
            target.cubicTo(11.44800f, 4.00000f, 11.00000f, 3.55200f, 11.00000f, 3.00000f);
            target.closeSubPath();
            break;
        case Id::iDemon:
            target.startNewSubPath(5.00000f, 14.00000f);
            target.cubicTo(5.00000f, 10.13400f, 8.13400f, 7.00000f, 12.00000f, 7.00000f);
            target.cubicTo(15.86600f, 7.00000f, 19.00000f, 10.13400f, 19.00000f, 14.00000f);
            target.cubicTo(19.00000f, 17.86600f, 15.86600f, 21.00000f, 12.00000f, 21.00000f);
            target.cubicTo(8.13400f, 21.00000f, 5.00000f, 17.86600f, 5.00000f, 14.00000f);
            target.closeSubPath();
            target.startNewSubPath(6.50000f, 9.50000f);
            target.quadraticTo(4.00000f, 6.00000f, 4.50000f, 2.50000f);
            target.quadraticTo(7.50000f, 5.00000f, 9.50000f, 7.60000f);
            target.startNewSubPath(17.50000f, 9.50000f);
            target.quadraticTo(20.00000f, 6.00000f, 19.50000f, 2.50000f);
            target.quadraticTo(16.50000f, 5.00000f, 14.50000f, 7.60000f);
            target.startNewSubPath(8.50000f, 13.00000f);
            target.lineTo(10.50000f, 14.00000f);
            target.startNewSubPath(15.50000f, 13.00000f);
            target.lineTo(13.50000f, 14.00000f);
            target.startNewSubPath(9.50000f, 17.00000f);
            target.quadraticTo(12.00000f, 18.60000f, 14.50000f, 17.00000f);
            break;
        case Id::iTune:
            target.startNewSubPath(3.00000f, 10.00000f);
            target.lineTo(3.00000f, 14.00000f);
            target.startNewSubPath(7.00000f, 7.00000f);
            target.lineTo(7.00000f, 17.00000f);
            target.startNewSubPath(11.00000f, 4.00000f);
            target.lineTo(11.00000f, 20.00000f);
            target.startNewSubPath(15.00000f, 9.00000f);
            target.lineTo(15.00000f, 15.00000f);
            target.startNewSubPath(19.00000f, 5.00000f);
            target.lineTo(19.00000f, 19.00000f);
            target.startNewSubPath(23.00000f, 10.00000f);
            target.lineTo(23.00000f, 14.00000f);
            break;
        case Id::iRoom:
            target.startNewSubPath(3.40000f, 12.00000f);
            target.cubicTo(3.40000f, 11.11600f, 4.11600f, 10.40000f, 5.00000f, 10.40000f);
            target.cubicTo(5.88400f, 10.40000f, 6.60000f, 11.11600f, 6.60000f, 12.00000f);
            target.cubicTo(6.60000f, 12.88400f, 5.88400f, 13.60000f, 5.00000f, 13.60000f);
            target.cubicTo(4.11600f, 13.60000f, 3.40000f, 12.88400f, 3.40000f, 12.00000f);
            target.closeSubPath();
            target.startNewSubPath(9.00000f, 8.00000f);
            target.quadraticTo(13.00000f, 12.00000f, 9.00000f, 16.00000f);
            target.startNewSubPath(12.50000f, 5.50000f);
            target.quadraticTo(19.00000f, 12.00000f, 12.50000f, 18.50000f);
            target.startNewSubPath(16.00000f, 3.00000f);
            target.quadraticTo(25.00000f, 12.00000f, 16.00000f, 21.00000f);
            break;
        case Id::iWater:
            target.startNewSubPath(2.00000f, 15.00000f);
            target.quadraticTo(5.00000f, 12.00000f, 8.00000f, 15.00000f);
            target.quadraticTo(11.00000f, 18.00000f, 14.00000f, 15.00000f);
            target.quadraticTo(17.00000f, 12.00000f, 22.00000f, 15.00000f);
            target.startNewSubPath(2.00000f, 20.00000f);
            target.quadraticTo(5.00000f, 17.00000f, 8.00000f, 20.00000f);
            target.quadraticTo(11.00000f, 23.00000f, 14.00000f, 20.00000f);
            target.quadraticTo(17.00000f, 17.00000f, 22.00000f, 20.00000f);
            target.startNewSubPath(6.00000f, 8.00000f);
            target.cubicTo(6.00000f, 6.89500f, 6.89500f, 6.00000f, 8.00000f, 6.00000f);
            target.cubicTo(9.10500f, 6.00000f, 10.00000f, 6.89500f, 10.00000f, 8.00000f);
            target.cubicTo(10.00000f, 9.10500f, 9.10500f, 10.00000f, 8.00000f, 10.00000f);
            target.cubicTo(6.89500f, 10.00000f, 6.00000f, 9.10500f, 6.00000f, 8.00000f);
            target.closeSubPath();
            target.startNewSubPath(13.60000f, 4.00000f);
            target.cubicTo(13.60000f, 3.22700f, 14.22700f, 2.60000f, 15.00000f, 2.60000f);
            target.cubicTo(15.77300f, 2.60000f, 16.40000f, 3.22700f, 16.40000f, 4.00000f);
            target.cubicTo(16.40000f, 4.77300f, 15.77300f, 5.40000f, 15.00000f, 5.40000f);
            target.cubicTo(14.22700f, 5.40000f, 13.60000f, 4.77300f, 13.60000f, 4.00000f);
            target.closeSubPath();
            target.startNewSubPath(16.00000f, 10.00000f);
            target.cubicTo(16.00000f, 9.44800f, 16.44800f, 9.00000f, 17.00000f, 9.00000f);
            target.cubicTo(17.55200f, 9.00000f, 18.00000f, 9.44800f, 18.00000f, 10.00000f);
            target.cubicTo(18.00000f, 10.55200f, 17.55200f, 11.00000f, 17.00000f, 11.00000f);
            target.cubicTo(16.44800f, 11.00000f, 16.00000f, 10.55200f, 16.00000f, 10.00000f);
            target.closeSubPath();
            break;
        case Id::iTape:
            target.startNewSubPath(4.00000f, 5.00000f);
            target.lineTo(20.00000f, 5.00000f);
            target.quadraticTo(22.00000f, 5.00000f, 22.00000f, 7.00000f);
            target.lineTo(22.00000f, 17.00000f);
            target.quadraticTo(22.00000f, 19.00000f, 20.00000f, 19.00000f);
            target.lineTo(4.00000f, 19.00000f);
            target.quadraticTo(2.00000f, 19.00000f, 2.00000f, 17.00000f);
            target.lineTo(2.00000f, 7.00000f);
            target.quadraticTo(2.00000f, 5.00000f, 4.00000f, 5.00000f);
            target.closeSubPath();
            target.startNewSubPath(5.75000f, 11.00000f);
            target.cubicTo(5.75000f, 9.75700f, 6.75700f, 8.75000f, 8.00000f, 8.75000f);
            target.cubicTo(9.24300f, 8.75000f, 10.25000f, 9.75700f, 10.25000f, 11.00000f);
            target.cubicTo(10.25000f, 12.24300f, 9.24300f, 13.25000f, 8.00000f, 13.25000f);
            target.cubicTo(6.75700f, 13.25000f, 5.75000f, 12.24300f, 5.75000f, 11.00000f);
            target.closeSubPath();
            target.startNewSubPath(13.75000f, 11.00000f);
            target.cubicTo(13.75000f, 9.75700f, 14.75700f, 8.75000f, 16.00000f, 8.75000f);
            target.cubicTo(17.24300f, 8.75000f, 18.25000f, 9.75700f, 18.25000f, 11.00000f);
            target.cubicTo(18.25000f, 12.24300f, 17.24300f, 13.25000f, 16.00000f, 13.25000f);
            target.cubicTo(14.75700f, 13.25000f, 13.75000f, 12.24300f, 13.75000f, 11.00000f);
            target.closeSubPath();
            target.startNewSubPath(10.00000f, 11.00000f);
            target.lineTo(14.00000f, 11.00000f);
            target.startNewSubPath(6.00000f, 19.00000f);
            target.lineTo(8.00000f, 16.00000f);
            target.lineTo(16.00000f, 16.00000f);
            target.lineTo(18.00000f, 19.00000f);
            break;
        case Id::iMulti:
            target.startNewSubPath(5.00000f, 12.00000f);
            target.lineTo(5.00000f, 7.00000f);
            target.lineTo(9.00000f, 7.00000f);
            target.startNewSubPath(5.00000f, 17.00000f);
            target.lineTo(9.00000f, 17.00000f);
            target.startNewSubPath(15.00000f, 7.00000f);
            target.lineTo(19.00000f, 7.00000f);
            target.lineTo(19.00000f, 17.00000f);
            target.lineTo(15.00000f, 17.00000f);
            target.startNewSubPath(9.00000f, 12.00000f);
            target.lineTo(15.00000f, 12.00000f);
            break;
        case Id::iEmpty:
            target.startNewSubPath(4.00000f, 6.00000f);
            target.lineTo(20.00000f, 6.00000f);
            target.lineTo(22.00000f, 16.00000f);
            target.lineTo(22.00000f, 20.00000f);
            target.lineTo(2.00000f, 20.00000f);
            target.lineTo(2.00000f, 16.00000f);
            target.closeSubPath();
            target.startNewSubPath(2.00000f, 15.00000f);
            target.lineTo(8.00000f, 15.00000f);
            target.lineTo(9.00000f, 17.00000f);
            target.lineTo(15.00000f, 17.00000f);
            target.lineTo(16.00000f, 15.00000f);
            target.lineTo(22.00000f, 15.00000f);
            break;
        case Id::iScreen:
            target.startNewSubPath(4.00000f, 3.00000f);
            target.lineTo(20.00000f, 3.00000f);
            target.quadraticTo(22.00000f, 3.00000f, 22.00000f, 5.00000f);
            target.lineTo(22.00000f, 15.00000f);
            target.quadraticTo(22.00000f, 17.00000f, 20.00000f, 17.00000f);
            target.lineTo(4.00000f, 17.00000f);
            target.quadraticTo(2.00000f, 17.00000f, 2.00000f, 15.00000f);
            target.lineTo(2.00000f, 5.00000f);
            target.quadraticTo(2.00000f, 3.00000f, 4.00000f, 3.00000f);
            target.closeSubPath();
            target.startNewSubPath(8.00000f, 21.00000f);
            target.lineTo(16.00000f, 21.00000f);
            target.startNewSubPath(12.00000f, 17.00000f);
            target.lineTo(12.00000f, 21.00000f);
            break;
        case Id::iSpark:
            target.startNewSubPath(10.00000f, 3.00000f);
            target.quadraticTo(10.00000f, 12.00000f, 2.00000f, 13.00000f);
            target.quadraticTo(10.00000f, 13.00000f, 10.00000f, 22.00000f);
            target.quadraticTo(10.00000f, 13.00000f, 18.00000f, 13.00000f);
            target.quadraticTo(10.00000f, 12.00000f, 10.00000f, 3.00000f);
            target.closeSubPath();
            target.startNewSubPath(18.00000f, 2.00000f);
            target.lineTo(18.00000f, 8.00000f);
            target.startNewSubPath(15.00000f, 5.00000f);
            target.lineTo(21.00000f, 5.00000f);
            break;
        case Id::iTimer:
            target.startNewSubPath(4.30000f, 14.00000f);
            target.cubicTo(4.30000f, 9.74700f, 7.74700f, 6.30000f, 12.00000f, 6.30000f);
            target.cubicTo(16.25300f, 6.30000f, 19.70000f, 9.74700f, 19.70000f, 14.00000f);
            target.cubicTo(19.70000f, 18.25300f, 16.25300f, 21.70000f, 12.00000f, 21.70000f);
            target.cubicTo(7.74700f, 21.70000f, 4.30000f, 18.25300f, 4.30000f, 14.00000f);
            target.closeSubPath();
            target.startNewSubPath(12.00000f, 6.00000f);
            target.lineTo(12.00000f, 3.00000f);
            target.startNewSubPath(9.00000f, 2.00000f);
            target.lineTo(15.00000f, 2.00000f);
            target.startNewSubPath(12.00000f, 14.00000f);
            target.lineTo(15.00000f, 11.00000f);
            target.startNewSubPath(18.00000f, 8.00000f);
            target.lineTo(20.00000f, 6.00000f);
            break;
        case Id::iFolderPlus:
            target.startNewSubPath(2.50000f, 6.00000f);
            target.quadraticTo(2.50000f, 4.00000f, 5.00000f, 4.00000f);
            target.lineTo(9.00000f, 4.00000f);
            target.lineTo(11.00000f, 7.00000f);
            target.lineTo(20.00000f, 7.00000f);
            target.quadraticTo(22.00000f, 7.00000f, 22.00000f, 9.00000f);
            target.lineTo(22.00000f, 18.00000f);
            target.quadraticTo(22.00000f, 20.00000f, 20.00000f, 20.00000f);
            target.lineTo(5.00000f, 20.00000f);
            target.quadraticTo(2.50000f, 20.00000f, 2.50000f, 18.00000f);
            target.closeSubPath();
            target.startNewSubPath(9.00000f, 13.00000f);
            target.lineTo(15.00000f, 13.00000f);
            target.startNewSubPath(12.00000f, 10.00000f);
            target.lineTo(12.00000f, 16.00000f);
            break;
    }
}
} // namespace voixlab_art
