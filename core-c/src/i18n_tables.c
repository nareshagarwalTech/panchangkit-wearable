/*
 * PanchangKit - zero-allocation multilingual UTF-8 string tables.
 * SPDX-License-Identifier: MIT
 *
 * Languages: EN, HI (Devanagari), GU, MR, TE, TA, KN.
 * Tables: 12 masas, 2 pakshas, 16 tithi names (14 shared + Purnima +
 * Amavasya), 27 nakshatras. All data is const and lives in .rodata.
 *
 * Names follow the everyday regional panchang usage (e.g. Gujarati "Bij",
 * "Punam"; Tamil nakshatra names) rather than transliterated Sanskrit.
 */
#include "panchang.h"

#define PK_TITHI_NAMES 16 /* index 14 = Purnima, index 15 = Amavasya */

static const char *const PK_LANG_CODE[PANCHANG_LANG_COUNT] = {"en", "hi", "gu", "mr",
                                                              "te", "ta", "kn"};

static const char *const PK_MASA[PANCHANG_LANG_COUNT][12] = {
    {"Chaitra", "Vaishakha", "Jyeshtha", "Ashadha", "Shravana", "Bhadrapada", "Ashwin", "Kartika",
     "Margashirsha", "Pausha", "Magha", "Phalguna"},
    {"चैत्र", "वैशाख", "ज्येष्ठ", "आषाढ़", "श्रावण", "भाद्रपद", "आश्विन", "कार्तिक", "मार्गशीर्ष", "पौष", "माघ",
     "फाल्गुन"},
    {"ચૈત્ર", "વૈશાખ", "જેઠ", "અષાઢ", "શ્રાવણ", "ભાદરવો", "આસો", "કારતક", "માગશર", "પોષ", "મહા",
     "ફાગણ"},
    {"चैत्र", "वैशाख", "ज्येष्ठ", "आषाढ", "श्रावण", "भाद्रपद", "अश्विन", "कार्तिक", "मार्गशीर्ष", "पौष", "माघ",
     "फाल्गुन"},
    {"చైత్రం", "వైశాఖం", "జ్యేష్ఠం", "ఆషాఢం", "శ్రావణం", "భాద్రపదం", "ఆశ్వయుజం", "కార్తీకం",
     "మార్గశిరం", "పుష్యం", "మాఘం", "ఫాల్గుణం"},
    {"சைத்ரம்", "வைசாகம்", "ஜேஷ்டம்", "ஆஷாடம்", "சிராவணம்", "பாத்ரபதம்", "ஆஸ்வினம்",
     "கார்த்திகம்", "மார்கசீர்ஷம்", "பௌஷம்", "மாகம்", "பால்குனம்"},
    {"ಚೈತ್ರ", "ವೈಶಾಖ", "ಜ್ಯೇಷ್ಠ", "ಆಷಾಢ", "ಶ್ರಾವಣ", "ಭಾದ್ರಪದ", "ಆಶ್ವಯುಜ", "ಕಾರ್ತಿಕ", "ಮಾರ್ಗಶಿರ",
     "ಪುಷ್ಯ", "ಮಾಘ", "ಫಾಲ್ಗುಣ"}};

static const char *const PK_PAKSHA[PANCHANG_LANG_COUNT][2] = {
    {"Shukla", "Krishna"}, {"शुक्ल", "कृष्ण"}, {"સુદ", "વદ"},     {"शुक्ल", "कृष्ण"},
    {"శుక్ల", "కృష్ణ"},      {"சுக்ல", "கிருஷ்ண"}, {"ಶುಕ್ಲ", "ಕೃಷ್ಣ"}};

static const char *const PK_TITHI[PANCHANG_LANG_COUNT][PK_TITHI_NAMES] = {
    {"Pratipada", "Dwitiya", "Tritiya", "Chaturthi", "Panchami", "Shashthi", "Saptami", "Ashtami",
     "Navami", "Dashami", "Ekadashi", "Dwadashi", "Trayodashi", "Chaturdashi", "Purnima",
     "Amavasya"},
    {"प्रतिपदा", "द्वितीया", "तृतीया", "चतुर्थी", "पंचमी", "षष्ठी", "सप्तमी", "अष्टमी", "नवमी", "दशमी",
     "एकादशी", "द्वादशी", "त्रयोदशी", "चतुर्दशी", "पूर्णिमा", "अमावस्या"},
    {"એકમ", "બીજ", "ત્રીજ", "ચોથ", "પાંચમ", "છઠ", "સાતમ", "આઠમ", "નોમ", "દશમ", "અગિયારસ",
     "બારસ", "તેરસ", "ચૌદસ", "પૂનમ", "અમાસ"},
    {"प्रतिपदा", "द्वितीया", "तृतीया", "चतुर्थी", "पंचमी", "षष्ठी", "सप्तमी", "अष्टमी", "नवमी", "दशमी",
     "एकादशी", "द्वादशी", "त्रयोदशी", "चतुर्दशी", "पौर्णिमा", "अमावस्या"},
    {"పాడ్యమి", "విదియ", "తదియ", "చవితి", "పంచమి", "షష్ఠి", "సప్తమి", "అష్టమి", "నవమి", "దశమి",
     "ఏకాదశి", "ద్వాదశి", "త్రయోదశి", "చతుర్దశి", "పౌర్ణమి", "అమావాస్య"},
    {"பிரதமை", "துவிதியை", "திருதியை", "சதுர்த்தி", "பஞ்சமி", "சஷ்டி", "சப்தமி", "அஷ்டமி",
     "நவமி", "தசமி", "ஏகாதசி", "துவாதசி", "திரயோதசி", "சதுர்த்தசி", "பௌர்ணமி",
     "அமாவாசை"},
    {"ಪಾಡ್ಯ", "ಬಿದಿಗೆ", "ತದಿಗೆ", "ಚೌತಿ", "ಪಂಚಮಿ", "ಷಷ್ಠಿ", "ಸಪ್ತಮಿ", "ಅಷ್ಟಮಿ", "ನವಮಿ", "ದಶಮಿ",
     "ಏಕಾದಶಿ", "ದ್ವಾದಶಿ", "ತ್ರಯೋದಶಿ", "ಚತುರ್ದಶಿ", "ಹುಣ್ಣಿಮೆ", "ಅಮಾವಾಸ್ಯೆ"}};

static const char *const PK_NAKSHATRA[PANCHANG_LANG_COUNT][27] = {
    {"Ashwini",        "Bharani",          "Krittika",         "Rohini",    "Mrigashira",
     "Ardra",          "Punarvasu",        "Pushya",           "Ashlesha",  "Magha",
     "Purva Phalguni", "Uttara Phalguni",  "Hasta",            "Chitra",    "Swati",
     "Vishakha",       "Anuradha",         "Jyeshtha",         "Mula",      "Purva Ashadha",
     "Uttara Ashadha", "Shravana",         "Dhanishta",        "Shatabhisha",
     "Purva Bhadrapada", "Uttara Bhadrapada", "Revati"},
    {"अश्विनी", "भरणी", "कृत्तिका", "रोहिणी", "मृगशिरा", "आर्द्रा", "पुनर्वसु", "पुष्य", "आश्लेषा", "मघा",
     "पूर्वा फाल्गुनी", "उत्तरा फाल्गुनी", "हस्त", "चित्रा", "स्वाति", "विशाखा", "अनुराधा", "ज्येष्ठा", "मूल",
     "पूर्वाषाढ़ा", "उत्तराषाढ़ा", "श्रवण", "धनिष्ठा", "शतभिषा", "पूर्वाभाद्रपद", "उत्तराभाद्रपद", "रेवती"},
    {"અશ્વિની", "ભરણી", "કૃત્તિકા", "રોહિણી", "મૃગશીર્ષ", "આર્દ્રા", "પુનર્વસુ", "પુષ્ય", "આશ્લેષા",
     "મઘા", "પૂર્વા ફાલ્ગુની", "ઉત્તરા ફાલ્ગુની", "હસ્ત", "ચિત્રા", "સ્વાતિ", "વિશાખા", "અનુરાધા",
     "જ્યેષ્ઠા", "મૂળ", "પૂર્વાષાઢા", "ઉત્તરાષાઢા", "શ્રવણ", "ધનિષ્ઠા", "શતભિષા", "પૂર્વાભાદ્રપદ",
     "ઉત્તરાભાદ્રપદ", "રેવતી"},
    {"अश्विनी", "भरणी", "कृत्तिका", "रोहिणी", "मृगशीर्ष", "आर्द्रा", "पुनर्वसु", "पुष्य", "आश्लेषा", "मघा",
     "पूर्वा फाल्गुनी", "उत्तरा फाल्गुनी", "हस्त", "चित्रा", "स्वाती", "विशाखा", "अनुराधा", "ज्येष्ठा", "मूळ",
     "पूर्वाषाढा", "उत्तराषाढा", "श्रवण", "धनिष्ठा", "शततारका", "पूर्वाभाद्रपदा", "उत्तराभाद्रपदा", "रेवती"},
    {"అశ్విని", "భరణి", "కృత్తిక", "రోహిణి", "మృగశిర", "ఆరుద్ర", "పునర్వసు", "పుష్యమి", "ఆశ్లేష",
     "మఘ", "పుబ్బ", "ఉత్తర", "హస్త", "చిత్త", "స్వాతి", "విశాఖ", "అనూరాధ", "జ్యేష్ఠ", "మూల",
     "పూర్వాషాఢ", "ఉత్తరాషాఢ", "శ్రవణం", "ధనిష్ఠ", "శతభిషం", "పూర్వాభాద్ర", "ఉత్తరాభాద్ర",
     "రేవతి"},
    {"அசுவினி", "பரணி", "கார்த்திகை", "ரோகிணி", "மிருகசீரிடம்", "திருவாதிரை", "புனர்பூசம்",
     "பூசம்", "ஆயில்யம்", "மகம்", "பூரம்", "உத்திரம்", "அஸ்தம்", "சித்திரை", "சுவாதி",
     "விசாகம்", "அனுஷம்", "கேட்டை", "மூலம்", "பூராடம்", "உத்திராடம்", "திருவோணம்",
     "அவிட்டம்", "சதயம்", "பூரட்டாதி", "உத்திரட்டாதி", "ரேவதி"},
    {"ಅಶ್ವಿನಿ", "ಭರಣಿ", "ಕೃತ್ತಿಕಾ", "ರೋಹಿಣಿ", "ಮೃಗಶಿರ", "ಆರಿದ್ರಾ", "ಪುನರ್ವಸು", "ಪುಷ್ಯ", "ಆಶ್ಲೇಷ",
     "ಮಘ", "ಪುಬ್ಬ", "ಉತ್ತರ", "ಹಸ್ತ", "ಚಿತ್ತ", "ಸ್ವಾತಿ", "ವಿಶಾಖ", "ಅನುರಾಧ", "ಜ್ಯೇಷ್ಠ", "ಮೂಲ",
     "ಪೂರ್ವಾಷಾಢ", "ಉತ್ತರಾಷಾಢ", "ಶ್ರವಣ", "ಧನಿಷ್ಠ", "ಶತಭಿಷ", "ಪೂರ್ವಾಭಾದ್ರ", "ಉತ್ತರಾಭಾದ್ರ",
     "ರೇವತಿ"}};

static const char *const PK_MOON_PHASE[PANCHANG_MOON_PHASE_COUNT] = {
    "New Moon",  "Waxing Crescent", "First Quarter", "Waxing Gibbous",
    "Full Moon", "Waning Gibbous",  "Last Quarter",  "Waning Crescent"};

static bool lang_ok(panchang_lang_t lang)
{
    return (int)lang >= 0 && (int)lang < (int)PANCHANG_LANG_COUNT;
}

const char *panchang_lang_code(panchang_lang_t lang)
{
    return lang_ok(lang) ? PK_LANG_CODE[lang] : "";
}

const char *panchang_masa_name(panchang_lang_t lang, uint8_t masa_index)
{
    return (lang_ok(lang) && masa_index < 12) ? PK_MASA[lang][masa_index] : "";
}

const char *panchang_paksha_name(panchang_lang_t lang, uint8_t paksha)
{
    return (lang_ok(lang) && paksha < 2) ? PK_PAKSHA[lang][paksha] : "";
}

const char *panchang_tithi_name(panchang_lang_t lang, uint8_t tithi_index)
{
    uint8_t slot;
    if (!lang_ok(lang) || tithi_index < 1 || tithi_index > 30) {
        return "";
    }
    if (tithi_index == 15) {
        slot = 14; /* Purnima */
    } else if (tithi_index == 30) {
        slot = 15; /* Amavasya */
    } else {
        slot = (uint8_t)((tithi_index - 1) % 15);
    }
    return PK_TITHI[lang][slot];
}

const char *panchang_nakshatra_name(panchang_lang_t lang, uint8_t nakshatra)
{
    return (lang_ok(lang) && nakshatra >= 1 && nakshatra <= 27) ? PK_NAKSHATRA[lang][nakshatra - 1]
                                                                 : "";
}

const char *panchang_moon_phase_name(uint8_t phase)
{
    return phase < PANCHANG_MOON_PHASE_COUNT ? PK_MOON_PHASE[phase] : "";
}
