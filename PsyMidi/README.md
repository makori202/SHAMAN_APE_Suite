# PsyMidi – מחולל MIDI לטראנס | SHAMAN APE (Windows, VST3)

מחליף את GoaMidiArchitect. בוחרים סגנון, חלק (בס / אסיד / ליד...), סולם וטוניקה – והפלאגין מייצר תבנית MIDI שמתאימה לסגנון, ושולח אותה לטראק אחר באבלטון בזמן אמת, או שגוררים אותה כקובץ.

## מה בפנים
- **6 סגנונות**: Full-On, Goa, Dark/Forest, Prog Psy, Uplifting, Psy-Tech. כל אחד משנה את הריתמוס, ההעדפה לצלילים בסולם, ההרמוניות והטמפו המומלץ.
- **14 חלקים**: Bass, Acid, Lead, Pluck, Arp, Chords, Pad, Atmos, FX/Zap, Drums + כלים חיים: Guitar, Violin, Flute, Sitar/Oud (עם צלילי קישוט).
- **13 סולמות**: Phrygian, Phrygian Dominant, Double Harmonic, Hungarian Minor, Harmonic Minor, Natural Minor, Hirajoshi, Dorian #4, Locrian, Dorian, Melodic Minor, Persian, Minor Pentatonic.
- BARS 1/2/4/8/16, GRID (1/16, 1/16T, 1/8, 1/32), 12 טוניקות, Octave, Density, Variation, Note Length, Swing, Humanize, Accent, Kick Hole.
- **GENERATE** (וריאציה חדשה) + **UNDO/REDO** + **A/B** (שתי הגדרות מלאות).
- **DRAG MIDI** (גרירה ישר לטראק באבלטון) ו-**SAVE .MID**.
- פסנתר-רול עם קו נגינה. תיבת עזרה למטה מסבירה כל כפתור כשעוברים עליו עם העכבר.

## הכללים המוזיקליים שמובנים (איך זה לא סתם MIDI אקראי)
- בס פסיי מתגלגל: 3 תווי 1/16 קצרים אחרי כל קיק; הראשון שאחרי הקיק שקט יותר (תחושת "גלגול"). צעד הקיק נשאר ריק (KICK HOLE).
- Prog ו-Uplifting: בס על ה-8 הנגדי (off-beat) ותווים ארוכים יותר.
- Goa: קפיצות אוקטבה, גאלופ, מלודיות מקושתות עם צלילי קישוט.
- Dark: בס דליל כבד, הרבה b2, מלודיות איטיות.
- Psy-Tech: סינקופות, שברי 1/32, צלילים קצרים.
- סוף כל תבנית: תו אחרון חוזר לטוניקה, ובשורה האחרונה יש פיל/וריאציה.
- טווחי טמפו מוצגים לפי הסגנון (Full-On 140-148, Dark 150+, Prog ~128-136 וכו').

## חשוב לדעת (כנות)
- הקוד של התבניות נבדק כאן בבדיקות אוטומטיות (6,720 שילובים: תווים בסולם, גבולות, ללא חפיפה, קובץ MIDI תקין). **קוד הפלאגין/הממשק (JUCE) לא קומפל כאן** – הוא מתקמפל ב-GitHub. אם יש שגיאה, שלח לי את הטקסט האדום ואתקן.
- "מתאים לסגנון" = כללים שלמדתי ממקורות ומהידע שלי, ולא ביטחון מוחלט. האוזן שלך מחליטה – שחק עם Density ו-Variation.
- אבלטון לא מארח פלאגיני MIDI-effect, לכן PsyMidi מוגדר ככלי (Instrument) שמוציא MIDI.

## שימוש באבלטון
1. גרור את PsyMidi לטראק MIDI חדש.
2. צור טראק MIDI שני עם הסינת' שלך (Serum וכו').
3. בטראק השני: **MIDI From** = הטראק של PsyMidi, ו-**Monitor = In**.
4. לחץ Play. הבחירות בפלאגין משתנות מיד.
5. אוהב תבנית? גרור **DRAG MIDI** לטראק MIDI כדי לקבל קליפ אמיתי.

## בנייה (GitHub Actions)
1. repo חדש ב-GitHub, העלה את כל התיקייה (Source, Resources, tests, CMakeLists.txt).
2. צור ידנית `.github/workflows/main.yml` (GitHub מדלג על תיקיות מוסתרות בגרירה) והדבק את ה-YAML מקובץ זה בתיקייה.
3. Actions → Build PsyMidi (Windows) → Run workflow.
4. כשהוא ירוק: Artifacts → PsyMidi-Windows-VST3 → הורד.
5. העתק את `PsyMidi.vst3` ל-`C:\Program Files\Common Files\VST3`, ב-Ableton: Rescan.
