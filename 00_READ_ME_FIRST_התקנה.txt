SHAMAN APE SUITE - התקנה (Windows, VST3)
========================================

התקנה (3 צעדים)
---------------
1. הורד את הקובץ מהקישור הקבוע (תמיד הגרסה האחרונה):
   https://github.com/makori202/SHAMAN_APE_Suite/releases/latest/download/SHAMAN-APE-Suite-Windows.zip
2. חלץ את ה-zip לתיקייה. קליק ימני על INSTALL_SHAMAN_APE.bat > Run as administrator.
   בסוף כתוב Done.
   (בלי הרשאות מנהל: העתק כל תיקיית .vst3 אל C:\Program Files\Common Files\VST3)
3. אבלטון: Preferences > Plug-ins. הפעל Use VST3 Plug-In System Folders ולחץ Rescan
   (Alt + Rescan מנסה שוב פלאגינים שנכשלו).
   הפלאגינים: Plug-ins > VST3 > SHAMAN APE, או חיפוש Psy.

כל push לריפו בונה מחדש את כל הפלאגינים (כ-20 דקות) ומחליף את ה-Release "newest build".
אם הקישור עוד לא עובד: ה-build הראשון עם התכונה הזו עוד לא הסתיים. בינתיים:
GitHub > Actions > הריצה הירוקה האחרונה > Artifacts.

לבנות רק פלאגין אחד (מהיר): Actions > Build SHAMAN APE Suite (Windows) > Run workflow >
בשדה plugins כתוב למשל PsyMidi או PsyMidi,PsyRiser > Run workflow. בנייה חלקית מורידים מ-Artifacts
ולא מחליפה את ה-Release.

איפה כל פלאגין נמצא ומה הוא
---------------------------
 כלים (טראק MIDI): PsyBass, PsyRoll, PsyRiser, PsyMidi (שולח MIDI לטראק אחר)
 אפקטים (טראק אודיו): PsyLock, PsyGate, PsyEcho, PsyRamp, PsyMorphFX, PsyWide, PsyClip
 מדריך קצר עם הכל: הקישור שבצ'אט עם בוני.
