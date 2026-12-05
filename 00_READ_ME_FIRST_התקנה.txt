SHAMAN APE SUITE - התקנה צעד אחר צעד (Windows, VST3)
=====================================================

מה יש בתיקייה הזו
-----------------
זה קוד המקור של 9 הפלאגינים (PsyLock, PsyBass, PsyMidi, PsyGate, PsyWide,
PsyClip, PsyRiser, PsyMorphFX, PsyRamp). את הקוד לא מתקינים ישירות: GitHub בונה ממנו
קבצי VST3, ואותם מתקינים. זה פעם אחת, ואחר כך עדכון = אותם צעדים.

חלק א - בנייה ב-GitHub (כ-15 דקות, פעם אחת)
--------------------------------------------
1. כנס ל-github.com, התחבר. לחץ על New repository (או השתמש בריפו הקיים).
   תן שם, למשל shaman-ape. לחץ Create repository.
2. לחץ על "uploading an existing file" (או Add file > Upload files).
3. חלץ את הזיפ הזה במחשב. גרור לחלון ה-GitHub את **כל מה שבתוך** תיקיית Suite:
   התיקיות shared, installer, PsyLock, PsyBass, PsyMidi, PsyGate, PsyWide,
   PsyClip, PsyRiser, PsyMorphFX, PsyRamp והקבצים CMakeLists.txt ו-README.md.
   (התיקיות צריכות להיות בשורש הריפו, לא בתוך תיקייה נוספת.)
   לחץ Commit changes.
4. התיקייה החבויה .github לא עוברת בגרירה. לכן: Add file > Create new file.
   בשדה השם הקלד בדיוק:   .github/workflows/main.yml
   פתח את הקובץ main.yml מהזיפ (בתוך .github\workflows) בפנקס רשימות,
   העתק הכול והדבק בחלון. לחץ Commit changes.
5. לחץ על לשונית Actions. בחר "Build SHAMAN APE Suite (Windows)".
   לחץ Run workflow > Run workflow. חכה 10-15 דקות עד שמופיע וי ירוק.
   אם משהו אדום: פתח אותו, העתק את הטקסט האדום ושלח לבוני.
6. לחץ על הריצה הירוקה. בתחתית, תחת Artifacts, לחץ על
   SHAMAN-APE-Suite-Windows-VST3 . יורד קובץ zip. חלץ אותו.

חלק ב - התקנה במחשב (דקה)
--------------------------
1. בתיקייה שחילצת (זו שמכילה תיקיות שנגמרות ב-.vst3) יש קובץ
   INSTALL_SHAMAN_APE.bat
2. קליק ימני עליו > Run as administrator > Yes.
   אם כתוב NOTHING WAS INSTALLED: אתה בתיקיית הקוד ולא בתיקייה שהורדת
   מ-Artifacts. חזור לתיקייה הנכונה.
3. כשכתוב Done, לחץ מקש כלשהו.

התקנה ידנית (אם אין לך הרשאות מנהל): העתק כל תיקיית .vst3 אל
   C:\Program Files\Common Files\VST3

חלק ג - Ableton Live 12
------------------------
1. Preferences > Plug-ins. הפעל Use VST3 Plug-In System Folders.
2. לחץ Rescan (החזק Alt בזמן הלחיצה כדי לנסות שוב פלאגינים שנכשלו).
3. Browser > Plug-ins > VST3 > תיקיית SHAMAN APE (או חפש Psy).

איפה כל פלאגין נמצא ומה הוא
---------------------------
 PsyLock    אפקט: שים על טראק הבס. מקשר קיק ובס.
 PsyBass    כלי (Instrument): טראק MIDI. תחזיק נוטה אחת ויש רול. כפתור HOLD TO PLAY לבדיקה.
 PsyMidi    כלי: שולח MIDI. טראק MIDI נוסף עם MIDI From = הטראק של PsyMidi + Monitor In.
            או גרור את DRAG MIDI לטראק. SAVE .MID שומר ב-Documents\SHAMAN APE\PsyMidi
 PsyGate    אפקט: על פאד / לידים / בס.
 PsyWide    אפקט: על מאסטר או על קבוצות. בס נשאר מונו. Stereoize ללידים מונו.
 PsyClip    אפקט: אחרון במאסטר. Low Protect מגן על הבס.
 PsyRiser   כלי: MIDI. רייזרים, אימפקטים. Drop Gap לחור לפני הדרופ.
 PsyMorphFX אפקט: פד XY. Bass Safe משאיר את הבס נקי.
 PsyRamp    אפקט: פילטר שזז לבד עם השיר. Rise = עלייה לפני כניסת חלק (בס/קיק: High-pass, פדים/לידים: Low-pass).
            LFO = אסיד ופדים. שים על הטראק עצמו. בלי אוטומציה.

מה חדש בגרסה הזו
-----------------
 PsyRamp    פלאגין חדש (תשיעי): Rise לפני כניסת חלק + LFO לאסיד ופדים, מסונכרן לטמפו ולמיקום בשיר.
 PsyBass    Roll Offset (הזזת נוטות הרול 0-20ms אחרי הקיק), Auto-Roll קצר.
 PsyGate    Step Shape (Pluck / Swell) + 2 פריסטים חדשים.
 PsyWide    Stereoize בטוח למונו + פריסט Mono Lead to Wide.
 PsyClip    Low Protect (הבס לא נחתך ולא מקבל Drive).
 PsyRiser   Sound (חומר גלם), Low Cut, Width Motion, Snare Roll Steps, Drop Gap עד תיבה. Pitch Riser עד 6kHz.
 PsyMorphFX Bass Safe + Intensity + אפקטים רכים יותר. Mix ברירת מחדל 70%.
 כל הפלאגינים: עיצוב שטוח חדש, סגול וזהב.

המדריך המלא (בעברית): https://claude.ai/artifact/Bp7EAoNYZdmYpELNtnVAor

כנות: הכול נבדק אוטומטית ובקומפילציה, אבל לא נוסה בתוך Ableton ולא נשמע
באוזן. שלח צילום מסך ותיאור של מה לא טוב, ואני מתקן.


---
עדכון לילי 4.12.2026: תיקוני באגים (ראו AUDIT_REPORT_לילה.md), החלקת פרמטרים נגד קליקים, הגנת NaN, 27 פריסטים חדשים, כלי tools/fuzz.cpp ו-tools/validate_presets.py.
