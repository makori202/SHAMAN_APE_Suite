# דוח ביקורת לילית (4 בדצמבר 2026)

## מה נבדק
- כל 9 הפלאגינים: בדיקות יחידה קיימות, שוב תחת AddressSanitizer ו-UBSan (בלי שגיאות).
- כלי fuzz חדש (tools/fuzz.cpp): פרמטרים אקראיים בכל הטווחים, בלוקים של 1 עד 1500 דגימות, 8 קצבי דגימה (22k עד 192k), קלטים קיצוניים (שקט, רעש, +12 dB, DC, denormals). נבדק על PsyClip, PsyGate, PsyWide, PsyMorphFX, PsyRamp, PsyRiser. תוצאה: 0 כשלים ב-120 עד 150 סבבים.
- PsyLock ו-PsyBass: יש להם כבר בדיקות פרמטרים אקראיים פנימיות (עברו). לא הרצתי עליהם את ה-fuzz החדש.

## באגים שנמצאו ותוקנו
1. PsyMorphFX: Bass Safe נשאר עם תדר חיתוך שגוי אחרי החלפת sample rate (למשל ייצוא ב-48k או 96k). תוקן באיפוס ב-prepareToPlay.
2. PsyMorphFX: Mix על 0 עדיין הגביל את הסיגנל היבש. עכשיו המגביל פועל רק על חלק האפקט.
3. PsyRiser: הפרמטר End/High התחיל ב-500 Hz, אז הפריסטים Sub Boom (400) ו-Sub Drop (180) נחתכו ל-500 והישמעו גבוהים מדי. הטווח התחתון ירד ל-100 Hz.
4. קלטי NaN/Inf היו משאירים פילטרים מתים לצמיתות. נוסף scrub בכניסה של PsyClip, PsyGate, PsyWide, PsyMorphFX, PsyRamp, PsyLock.
5. קליקים באוטומציה: נוספה החלקה (12 ms) ל-Drive, Output, Mix ב-PsyClip; לכל הפקדים ב-PsyWide; ל-Depth, Mix ו-Output ב-PsyGate; ל-Output ו-Mix ב-PsyMorphFX.
6. PsyWide: זמן ה-Stereoize היה קבוע בדגימות (700) ולכן השתנה עם sample rate. עכשיו 16 ms תמיד.

## מה לא תוקן (ידוע)
- ב-PsyWide, Mix בין 0 ל-100% מערבב יבש לא מיושר בפאזה עם המעובד (הפילטרים מסובבים פאזה). ב-100% אין בעיה.
- PsyClip: Ceiling לא מוחלק בכוונה, כדי שהתקרה תישמר תמיד.
- PsyMorphFX Bass Safe: ה-Output בענף הבס לא מוחלק.
- PsyBass מונופוני. PsyRamp מניח 4/4.
- לא ניתן להריץ JUCE כאן: הכל מתקמפל מול הכותרות האמיתיות אבל לא רץ. ההאזנה והתחושה בפועל דורשות את האוזניים שלך.

## פריסטים חדשים
PsyGate +6, PsyWide +3, PsyClip +4, PsyRamp +6, PsyRiser +5, PsyMorphFX +3. כולם נבדקו עם tools/validate_presets.py (מזהים קיימים, ערכים בטווח).
