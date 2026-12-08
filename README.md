# SHAMAN APE Suite (Windows, VST3)

עשרה פלאגינים בריפו אחד. בונים הכל בלחיצה אחת, מורידים קובץ אחד, ולוחצים על קובץ התקנה.

| פלאגין | מה זה | סוג באבלטון |
|---|---|---|
| **PsyLock** | קיק ובס: הנמכה, פאזה, AUTO SETUP, LOOK | אפקט |
| **PsyBass** | סינת' בס פסיי עם Roller ו-Kick Lock | כלי (Instrument) |
| **PsyMidi** | מחולל MIDI לטראנס (סגנון, סולם, חלק) + גרירת MIDI | כלי שמוציא MIDI |
| **PsyGate** | גייט טראנס 16 צעדים מסונכרן לטמפו | אפקט |
| **PsyWide** | הרחבת סטריאו בשלוש להקות, בס תמיד מונו | אפקט |
| **PsyClip** | קליפר מאסטר עם Oversampling ותקרה בטוחה | אפקט |
| **PsyRiser** | רייזרים, אימפקטים, סאב דרופ, סנר רול. כל הסוגים והפריסטים מכוילים לאותה עוצמה (-18 dBFS RMS בקטע הכי חזק, פיק מתחת ל-1- dBFS), עם צלילים שקופצים ונעלמים (Movement), שכבת Air, ו-Tonal Climb שנוחת על הסולם שלך. גרירת WAV או שמירה לתיקייה | כלי (MIDI) |
| **PsyMorphFX** | פד XY שממזג 4 אפקטים, תנועה אוטומטית | אפקט |
| **PsyRamp** | פילטר שזז לבד בסנכרון לשיר: עלייה לפני כניסת חלק (בס/קיק/פד) ו-LFO לאסיד ופדים | אפקט |
| **PsyEcho** | דיליי פינג-פונג מסונכרן לטמפו שמתחבא כשהליד מנגן וחוזר ברווחים (Duck), עם Low/High Cut בתוך הפידבק ו-Wobble | אפקט |

## בנייה והתקנה (פעם אחת, ואחר כך עדכונים באותו אופן)
1. ב-GitHub: ריפו חדש (או הקיים). Add file, Upload files, גרור את **כל התוכן** של התיקייה הזו (Suite) חוץ מ-`.github`. התיקיות shared, installer, PsyLock... צריכות להיות בשורש הריפו.
2. Add file, Create new file. בשם הקובץ הקלד `.github/workflows/main.yml` והדבק את ה-YAML (נמצא בהודעה, וגם בקובץ `.github/workflows/main.yml` בזיפ). Commit.
3. Actions, Build SHAMAN APE Suite (Windows), Run workflow. כ-10-15 דקות.
4. כשסיים: בתוך הריצה, Artifacts, `SHAMAN-APE-Suite-Windows-VST3`. הורד וחלץ.
5. קליק ימני על `INSTALL_SHAMAN_APE.bat`, Run as administrator.
6. באבלטון: Preferences, Plug-ins, Rescan.

אם פלאגין אחד נכשל בבנייה, השאר ייבנו בכל זאת. תראה בלוג שורת `FAILED PLUGINS` ואת הטקסט האדום. שלח לי אותו.

## מה נבדק ומה לא
- כל ליבות ה-DSP (בדיקות אוטומטיות בכל תיקיית tests) עברו.
- כל קוד הפלאגין והממשק נבדק בקומפילציה מול JUCE 8.0.4 האמיתי, אבל **לא נבנה ולא נוסה בתוך אבלטון**.
- לא נבדק איך הסאונד נשמע באוזן. הערכים בפריסטים הם נקודות פתיחה.

## שימוש ב-PsyMidi
טראק MIDI עם PsyMidi. טראק MIDI שני עם הסינת'. בטראק השני: MIDI From = הטראק של PsyMidi, Monitor = In.

## שימוש ב-PsyRiser
טראק MIDI עם PsyRiser. שים תו MIDI בקליפ לפני הדרופ. כש-Fit to grid דולק, הרייזר מסתיים בדיוק על קו הגריד הבא. אפשר גם לגרור WAV מוכן מהכפתור DRAG WAV.

## מה חדש בגרסה זו
- **פלאגין חדש: PsyRamp.** פילטר שמתזמן את עצמו לפי מיקום השיר. Rise: כל פרייז (8/16/32 תיבות) הפילטר עולה בתיבות האחרונות ואז קופץ חזרה. LFO: אסיד (16 צעדים אקראיים עם Seed) ופדים (Stereo Phase). בלי לצייר אוטומציה.
- PsyBass: Roll Offset. PsyGate: Step Shape. PsyWide: Stereoize. PsyClip: Low Protect. PsyRiser: Sound, Low Cut, Width Motion, Snare Steps, Drop Gap. PsyMorphFX: Bass Safe.
- הוראות התקנה מלאות: `00_READ_ME_FIRST_התקנה.txt`


---
עדכון לילי 4.12.2026: תיקוני באגים (ראו AUDIT_REPORT_לילה.md), החלקת פרמטרים נגד קליקים, הגנת NaN, 27 פריסטים חדשים, כלי tools/fuzz.cpp ו-tools/validate_presets.py.
