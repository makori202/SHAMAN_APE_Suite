# PsyBass v1.1 — SHAMAN APE

## מה חדש
- **Auto Roll:** מחזיקים נוטה אחת והפלאגין מנגן בס מתגלגל (16 צעדים, צמוד לגריד של אבלטון). 5 תבניות + קפיצות אוקטבה. עובד כשהפרויקט מנגן.
- **3 גלים:** Saw, Pulse, FM Growl. עד 7 קולות unison.
- **פילטר:** Low-pass, Formant (תנועות A-E-I-O-U), Band-pass. Click לתחילת נוטה.
- **סאב:** Sine / Warm / Triangle, Fine Tune.
- **Kick Lock:** מקור הקיק: Off / Auto / Sidechain / BPM Grid / **MIDI Kick** (בלי סיידצ'יין, קיק לפי נוטת MIDI).
- **A/B:** כפתור גדול שמשווה עם ובלי Kick Lock בזמן שהטראק מנגן.
- **AUTO TIMING:** קורא את הטמפו מאבלטון ומכוון Hold ו-Release.
- **27 פריסטים**, שורת הסברים בתחתית (מרחפים עם העכבר על כל כפתור).

## סיידצ'יין
כן, יש סיידצ'יין מובנה (קלט Sidechain). אם אבלטון לא מציג אותו בפלאגין-אינסטרומנט, השתמש ב-BPM Grid או ב-MIDI Kick: הם עובדים בלי ניתוב אודיו.

**MIDI Kick:** בערוץ של הבס, MIDI From = ערוץ הקיק, והגדר Kick Note לנוטה של הקיק (ברירת מחדל C1). הנוטה הזו לא משמיעה צליל, היא רק מורידה את הבס.

## בנייה
כמו קודם: ריפו חדש, העלאת התוכן, יצירת `.github/workflows/main.yml` ידנית, Actions, הורדת ה-VST3 מ-Artifacts.

## בדיקות
`g++ -O2 -std=c++17 tests/bass_tests.cpp -o t && ./t` (T1-T14). `tests/make_presets_demo.cpp` מייצר WAV עם כל הפריסטים.
