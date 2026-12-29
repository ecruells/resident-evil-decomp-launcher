#include "core/LanguageText.h"

// Limits, from the screens that draw these:
//   save.json     names 5 cells, places 19 (two blanks first); "yes_no" has its
//                 second answer five cells after the first
//   prompts.json  38 cells a line; "yes_no" as above
//   options.json  key labels about 14 cells; in "menu", a row's label and value
//                 share 32 cells, the controls' names have 12
//   title.json    the typeface is capitals
// relauncher_cli selftest checks them.

namespace re1 {
namespace {

// ---------------------------------------------------------------------------
// French. Title, key names and "Oui  Non" are the PS1 discs'; places are the
// disc's memory card titles with the room added.
// ---------------------------------------------------------------------------
const char kFrTitle[] = R"json({
  "press_start": "APPUYER SUR UNE TOUCHE",
  "press_any": "APPUYER SUR UNE TOUCHE",
  "new_game": "NOUVELLE PARTIE",
  "load_game": "CHARGER PARTIE",
  "extra": "EXTRA",
  "options": "OPTIONS",
  "battle_game": "BATTLE GAME",
  "back": "RETOUR",
  "standard": "STANDARD",
  "training": "ENTRAÎNEMENT",
  "advanced": "AVANCÉ"
})json";

const char kFrSave[] = R"json({
  "name_chris": "CHRIS",
  "name_jill": "JILL ",
  "loc_mansion_room_1f": "  Maison Salle 1F",
  "loc_mansion_hall_1f": "  Maison Hall 1F",
  "loc_courtyard_room_b1": "  Cour Salle B1",
  "loc_guardhouse_1f": "  Poste garde 1F",
  "loc_laboratory_b3": "  Labo B3",
  "loc_mansion_storeroom_1f": "  Maison Réserve 1F",
  "loc_courtyard_path_b1": "  Cour Passage B1",
  "exit_save": "NE PAS SAUVEGARDER",
  "header_save": "SAUVEGARDER",
  "exit_load": "NE PAS CHARGER",
  "header_load": "CHARGER PARTIE",
  "overwrite": "ÉCRASER LES DONNÉES ?",
  "yes_no": " OUI  NON",
  "no_space_1": "ESPACE INSUFFISANT",
  "no_space_2": "SUR LE DISQUE DUR."
})json";

const char kFrPrompts[] = R"json({
  "return_title_1": "Appuyez sur F9 pour abandonner et",
  "return_title_2": "revenir à l'écran titre.",
  "return_title_3": "Autre touche: continuer la partie.",
  "exit_game_1": "Appuyez sur F9 pour quitter le jeu",
  "exit_game_2": "et revenir au bureau.",
  "exit_game_3": "Ou sur une autre touche pour",
  "exit_game_4": "revenir à l'écran titre.",
  "yes_no": "Oui  Non",
  "nothing": "-Rien-"
})json";

const char kFrOptions[] = R"json({
  "action_select": "ACTION/CHOISIR",
  "dash_cancel": "COURIR/ANNULER",
  "get_ready": "POINTER",
  "fwd_u_attack": "AVANT/ATT.SUP.",
  "back_l_attack": "ARRIÈRE/ATT.INF",
  "r_turn": "VIRER D.",
  "l_turn": "VIRER G.",
  "sub_screen": "MENU",
  "option": "OPTIONS",
  "pad_action": "ACTION",
  "pad_dash": "COURIR",
  "pad_get_ready": "POINTER",
  "pad_menu": "MENU",
  "pad_option": "OPTIONS",
  "pad_not_used": "INUTILISÉ",
  "menu": {
    "options": "OPTIONS",
    "options_display": "OPTIONS - AFFICHAGE",
    "options_input": "OPTIONS - COMMANDES",
    "options_audio": "OPTIONS - SON",
    "options_game": "OPTIONS - JEU",
    "display": "AFFICHAGE",
    "display_help": "MODE D'AFFICHAGE, RÉSOLUTION, SYNCHRO",
    "input": "COMMANDES",
    "input_help": "COMMANDES DU CLAVIER ET DE LA MANETTE",
    "audio": "SON",
    "audio_help": "SORTIE, VOLUMES, MUSIQUE DUAL SHOCK",
    "game": "JEU",
    "game_help": "MODE DE JEU, LANGUE ET RÈGLES",
    "bonus": "BONUS",
    "bonus_help": "TENUES ET ARMES BONUS",
    "exit_game": "QUITTER LE JEU",
    "exit_game_help": "REVENIR AU BUREAU",
    "exit_confirm": "QUITTER ET REVENIR AU BUREAU ?",
    "closing": "FERMETURE...",
    "back_to_title": "ÉCRAN TITRE",
    "back_to_title_help": "LA PROGRESSION NON SAUVEGARDÉE EST PERDUE",
    "back_to_title_confirm": "REVENIR À L'ÉCRAN TITRE ?",
    "back": "RETOUR",
    "back_title_help": "REVENIR À L'ÉCRAN TITRE",
    "back_game_help": "REPRENDRE LA PARTIE",
    "back_options_help": "REVENIR AU MENU DES OPTIONS",
    "yes": "OUI",
    "no": "NON",
    "on": "OUI",
    "off": "NON",
    "hint_menu": "ENTRÉE/ACTION:CHOISIR  ÉCHAP:RETOUR",
    "hint_tabs_keyboard": "Q/E:PAGE ENTRÉE:CHOISIR ÉCHAP:RETOUR",
    "hint_gamepad": "ACTION:CHOISIR  ANNULER:RETOUR",
    "playing": "EN COURS",
    "difficulty": "DIFFICULTÉ",
    "standard": "STANDARD",
    "window_mode": "MODE D'AFFICHAGE",
    "window_mode_help": "PLEIN ÉCRAN SANS BORDURE, IMAGE 4:3",
    "fullscreen": "PLEIN ÉCRAN",
    "windowed": "FENÊTRE",
    "resolution": "RÉSOLUTION",
    "resolution_full_help": "LE PLEIN ÉCRAN UTILISE LA TAILLE DU BUREAU",
    "resolution_window_help": "LES TAILLES LARGES GARDENT UNE IMAGE 4:3",
    "vsync": "SYNCHRO VERTICALE",
    "vsync_help": "ATTEND L'ÉCRAN À CHAQUE IMAGE",
    "apply": "APPLIQUER",
    "apply_help": "APPLIQUER LES CHANGEMENTS",
    "apply_none_help": "RIEN À APPLIQUER",
    "apply_on_leave_help": "LES CHANGEMENTS SONT APPLIQUÉS EN QUITTANT",
    "general": "GÉNÉRAL",
    "keyboard": "CLAVIER",
    "gamepad": "MANETTE",
    "up": "HAUT",
    "down": "BAS",
    "left": "GAUCHE",
    "right": "DROITE",
    "action": "ACTION",
    "run_cancel": "COURIR/ANNUL",
    "run": "COURIR",
    "cancel": "ANNULER",
    "item_turn_right": "OBJET À DROITE",
    "item_turn_left": "OBJET À GAUCHE",
    "item_zoom_in": "AGRANDIR OBJET",
    "item_zoom_out": "RÉDUIRE OBJET",
    "aim": "VISER",
    "inventory": "INVENTAIRE",
    "reset_keyboard": "RÉINITIALISER CLAVIER",
    "reset_keyboard_help": "RÉTABLIR LES TOUCHES PAR DÉFAUT",
    "reset_gamepad": "RÉINITIALISER MANETTE",
    "reset_gamepad_help": "RÉTABLIR LA MANETTE PAR DÉFAUT",
    "rebind_help": "CHOISISSEZ POUR MODIFIER CETTE COMMANDE",
    "press_key": "PRESSEZ UNE TOUCHE",
    "press_key_help": "APPUYEZ SUR LA NOUVELLE TOUCHE. ÉCHAP ANNULE",
    "press_button": "PRESSEZ UN BOUTON",
    "press_button_help": "APPUYEZ SUR LE NOUVEAU BOUTON. ÉCHAP ANNULE",
    "no_gamepad": "PAS DE MANETTE",
    "no_gamepad_help": "BRANCHEZ UNE MANETTE POUR LA CONFIGURER",
    "analog_stick": "STICK ANALOGIQUE",
    "classic": "CLASSIQUE",
    "analog_classic_help": "UNE DIRECTION AU-DELÀ DU TIERS DE LA COURSE DU STICK",
    "analog_off_help": "STICK IGNORÉ: CROIX DIRECTIONNELLE SEULE",
    "vibration": "VIBRATIONS",
    "vibration_help": "VIBRATIONS DE LA VERSION DUAL SHOCK (MANETTES XINPUT)",
    "output": "SORTIE",
    "output_help": "MONO RAMÈNE LA MUSIQUE AU CENTRE",
    "music_volume": "VOLUME MUSIQUE",
    "music_volume_help": "LA MUSIQUE DES SALLES",
    "sound_volume": "VOLUME DES SONS",
    "sound_volume_help": "EFFETS ET VOIX",
    "soundtrack": "BANDE-SON",
    "soundtrack_help": "LA MUSIQUE D'UNE AUTRE VERSION",
    "soundtrack_missing_help": "INSTALLEZ UNE AUTRE BANDE-SON AVEC LE LANCEUR",
    "dual_shock_movies": "VIDÉOS DUAL SHOCK",
    "dual_shock_movies_help": "LES VIDÉOS DE LA VERSION DUAL SHOCK, AVEC SA MUSIQUE",
    "changes_at_once_help": "LES CHANGEMENTS SONT IMMÉDIATS",
    "game_mode": "MODE DE JEU",
    "game_mode_help": "LA VERSION À JOUER. NÉCESSITE UN REDÉMARRAGE",
    "language": "LANGUE",
    "language_help": "LANGUE DES TEXTES. NÉCESSITE UN REDÉMARRAGE",
    "ps1_credits": "GÉNÉRIQUE PS1",
    "ps1_credits_help": "GÉNÉRIQUE DE LA PS1 PENDANT LA FIN",
    "ps1_credits_dc_help": "TOUJOURS ACTIF DANS LE DIRECTOR'S CUT",
    "ps1_credits_missing_help": "LES FICHIERS DU GÉNÉRIQUE PS1 NE SONT PAS INSTALLÉS",
    "ps1_subtitles": "SOUS-TITRES PS1",
    "ps1_subtitles_help": "SOUS-TITRES JAPONAIS SUR LE PROLOGUE",
    "ps1_subtitles_missing_help": "LES SOUS-TITRES NE SONT PAS INSTALLÉS",
    "skip_fmv": "PASSER LES VIDÉOS",
    "skip_fmv_help": "PERMET DE PASSER TOUTES LES VIDÉOS",
    "battle_game_help": "PROPOSE LE BATTLE GAME DE LA SATURN (EXTRA)",
    "battle_game_missing_help": "LES FICHIERS SATURN NE SONT PAS INSTALLÉS",
    "western_difficulty": "DIFFICULTÉ USA",
    "western_difficulty_help": "RÈGLES PS1 USA EN VERSION ORIGINALE ET DC (SAUF ENTRAÎNEMENT)",
    "hd_mode": "MODE HD",
    "hd_mode_help": "DÉCORS, TEXTURES ET POLICES HD. NÉCESSITE UN REDÉMARRAGE",
    "apply_restart": "APPLIQUER ET RELANCER",
    "apply_restart_help": "RELANCE LE JEU AVEC LES NOUVEAUX RÉGLAGES",
    "restarting": "REDÉMARRAGE...",
    "needs_restart": "CE CHANGEMENT EXIGE UN REDÉMARRAGE",
    "outfits_weapons": "TENUES / ARMES",
    "no_outfit_help": "AUCUNE AUTRE TENUE DÉBLOQUÉE",
    "outfit_default": "NORMAL",
    "outfit_alternate": "ALTERNATIF",
    "bonus_weapon_help": "PLACÉE DANS LA MALLE À CHAQUE NOUVELLE PARTIE",
    "no_weapon": "AUCUNE ARME DÉBLOQUÉE"
  }
})json";

const char kFrBattle[] = R"json({
  "score": "SCORE",
  "ranking": "CLASSEMENT",
  "name_chris": "CHRIS",
  "name_jill": "JILL",
  "life": "VIE",
  "clear_time": "TEMPS",
  "rank": "RANG",
  "save_question": "SAUVEGARDER",
  "continue_question": "CONTINUER",
  "yes": "OUI",
  "no": "NON",
  "stage_clear": "ZONE TERMINÉE!"
})json";

// 32: the PC's own typewriter message. 63: the Battle Game's.
const char kFrMessages[] = R"json({
  "messages": [
    null, null, null, null, null, null, null, null, null, null, null, null, null, null, null, null,
    null, null, null, null, null, null, null, null, null, null, null, null, null, null, null, null,
    "Vous pouvez sauvegarder \navec ceci.{page}Voulez-vous sauvegarder ?{yesno}{x:00 01 00}",
    null, null, null, null, null, null, null, null, null, null, null, null, null, null, null,
    null, null, null, null, null, null, null, null, null, null, null, null, null, null, null,
    "Vous devez vaincre\ntous les ennemis{page:48}et entrer dans\nla zone mystérieuse.{end:48}"
  ]
})json";

// 77 / 78: the sub machine guns. The French lines are in the German PC release.
const char kFrDescriptions[] = R"json({
  "descriptions": [
    null, null, null, null, null, null, null, null, null, null, null, null, null, null, null, null,
    null, null, null, null, null, null, null, null, null, null, null, null, null, null, null, null,
    null, null, null, null, null, null, null, null, null, null, null, null, null, null, null, null,
    null, null, null, null, null, null, null, null, null, null, null, null, null, null, null, null,
    null, null, null, null, null, null, null, null, null, null, null, null, null,
    "Une mitraillette chargée avec\ndes balles 9mm.",
    "Une mitraillette\nlégère automatique."
  ]
})json";

// ---------------------------------------------------------------------------
// German. Title, "Ja  Nein", key names, save screen and dialogs are the PC and
// PS1 releases', with the umlauts the PC's F9 dialogs leave out.
// ---------------------------------------------------------------------------
const char kDeTitle[] = R"json({
  "press_start": "DRÜCKEN SIE EINE BELIEBIGE TASTE",
  "press_any": "DRÜCKEN SIE EINE BELIEBIGE TASTE",
  "new_game": "NEUES SPIEL",
  "load_game": "SPIEL LADEN",
  "extra": "EXTRA",
  "options": "OPTIONEN",
  "battle_game": "BATTLE GAME",
  "back": "ZURÜCK",
  "standard": "STANDARD",
  "training": "TRAINING",
  "advanced": "FORTGESCHRITTEN"
})json";

const char kDeSave[] = R"json({
  "name_chris": "CHRIS",
  "name_jill": "JILL ",
  "loc_mansion_room_1f": "  H.RAUM 1F",
  "loc_mansion_hall_1f": "  H.HALLE 1F",
  "loc_courtyard_room_b1": "  GERÄTESCHUPPEN B1",
  "loc_guardhouse_1f": "  SCHLAFRÄUME 1F",
  "loc_laboratory_b3": "  LABORATORIUM B3",
  "loc_mansion_storeroom_1f": "  H.LAGER 1F",
  "loc_courtyard_path_b1": "  GARTENWEG B1",
  "exit_save": "NICHT SPEICHERN",
  "header_save": "SPIEL SPEICHERN",
  "exit_load": "NICHT LADEN",
  "header_load": "SPIEL LADEN",
  "overwrite": "DATEN ÜBERSCHREIBEN?",
  "yes_no": " JA   NEIN",
  "no_space_1": "FESTPLATTENSPEICHERPLATZ",
  "no_space_2": "NICHT AUSREICHEND."
})json";

const char kDePrompts[] = R"json({
  "return_title_1": "Drücken Sie F9, um abzubrechen und",
  "return_title_2": "zum Titelbild zurückzukehren.",
  "return_title_3": "Andere Taste: Spiel fortsetzen.",
  "exit_game_1": "Drücken Sie F9, um das Spiel zu",
  "exit_game_2": "beenden.",
  "exit_game_3": "Oder eine andere Taste, um zum",
  "exit_game_4": "Titelbild zurückzukehren.",
  "yes_no": "Ja   Nein",
  "nothing": "-Nichts-"
})json";

const char kDeOptions[] = R"json({
  "action_select": "AKTION/AUSWAHL",
  "dash_cancel": "RENNEN/ABBRUCH",
  "get_ready": "BEREIT",
  "fwd_u_attack": "VOR/ANGRIFF",
  "back_l_attack": "ZURÜCK/ANGRIFF",
  "r_turn": "R.DREHEN",
  "l_turn": "L.DREHEN",
  "sub_screen": "UNTERMENÜ",
  "option": "OPTIONEN",
  "pad_action": "AKTION",
  "pad_dash": "RENNEN",
  "pad_get_ready": "BEREIT",
  "pad_menu": "MENÜ",
  "pad_option": "OPTIONEN",
  "pad_not_used": "UNBENUTZT",
  "menu": {
    "options": "OPTIONEN",
    "options_display": "OPTIONEN - ANZEIGE",
    "options_input": "OPTIONEN - STEUERUNG",
    "options_audio": "OPTIONEN - TON",
    "options_game": "OPTIONEN - SPIEL",
    "options_bonus": "OPTIONEN - BONUS",
    "display": "ANZEIGE",
    "display_help": "FENSTERMODUS, AUFLÖSUNG, VSYNC",
    "input": "STEUERUNG",
    "input_help": "TASTATUR UND GAMEPAD",
    "audio": "TON",
    "audio_help": "AUSGABE, LAUTSTÄRKE, DUAL-SHOCK-MUSIK",
    "game": "SPIEL",
    "game_help": "SPIELMODUS, SPRACHE UND REGELN",
    "bonus": "BONUS",
    "bonus_help": "KOSTÜME UND BONUSWAFFEN",
    "exit_game": "SPIEL BEENDEN",
    "exit_game_help": "ZURÜCK ZUM DESKTOP",
    "exit_confirm": "SPIEL BEENDEN UND ZUM DESKTOP?",
    "closing": "WIRD BEENDET...",
    "back_to_title": "ZUM TITELBILD",
    "back_to_title_help": "NICHT GESPEICHERTER FORTSCHRITT GEHT VERLOREN",
    "back_to_title_confirm": "ZURÜCK ZUM TITELBILD?",
    "back": "ZURÜCK",
    "back_title_help": "ZURÜCK ZUM TITELBILD",
    "back_game_help": "ZURÜCK ZUM SPIEL",
    "back_options_help": "ZURÜCK ZU DEN OPTIONEN",
    "yes": "JA",
    "no": "NEIN",
    "on": "AN",
    "off": "AUS",
    "hint_menu": "ENTER/AKTION:WÄHLEN   ESC:ZURÜCK",
    "hint_tabs_keyboard": "Q/E:SEITE ENTER:WÄHLEN ESC:ZURÜCK",
    "hint_gamepad": "AKTION:WÄHLEN  ABBRECHEN:ZURÜCK",
    "playing": "AKTUELL",
    "difficulty": "SCHWIERIGKEIT",
    "standard": "STANDARD",
    "window_mode": "FENSTERMODUS",
    "window_mode_help": "RANDLOSES VOLLBILD, BILD IN 4:3",
    "fullscreen": "VOLLBILD",
    "windowed": "FENSTER",
    "resolution": "AUFLÖSUNG",
    "resolution_full_help": "VOLLBILD NUTZT DIE DESKTOPGRÖßE",
    "resolution_window_help": "BREITE FORMATE BEHALTEN EIN 4:3-BILD",
    "vsync_help": "WARTET BEI JEDEM BILD AUF DEN MONITOR",
    "apply": "ANWENDEN",
    "apply_help": "DIE ÄNDERUNGEN JETZT ANWENDEN",
    "apply_none_help": "KEINE ÄNDERUNGEN",
    "apply_on_leave_help": "ÄNDERUNGEN GELTEN BEIM VERLASSEN",
    "general": "ALLGEMEIN",
    "keyboard": "TASTATUR",
    "gamepad": "GAMEPAD",
    "up": "HOCH",
    "down": "RUNTER",
    "left": "LINKS",
    "right": "RECHTS",
    "action": "AKTION",
    "run_cancel": "RENNEN/ABBR.",
    "run": "RENNEN",
    "cancel": "ABBRECHEN",
    "item_turn_right": "OBJEKT RECHTS",
    "item_turn_left": "OBJEKT LINKS",
    "item_zoom_in": "OBJEKT GRÖßER",
    "item_zoom_out": "OBJEKT KLEINER",
    "aim": "ZIELEN",
    "inventory": "INVENTAR",
    "reset_keyboard": "TASTATUR ZURÜCKSETZEN",
    "reset_keyboard_help": "STANDARDTASTEN WIEDERHERSTELLEN",
    "reset_gamepad": "GAMEPAD ZURÜCKSETZEN",
    "reset_gamepad_help": "STANDARDBELEGUNG DES GAMEPADS WIEDERHERSTELLEN",
    "rebind_help": "AUSWÄHLEN, UM DIE BELEGUNG ZU ÄNDERN",
    "press_key": "TASTE DRÜCKEN",
    "press_key_help": "NEUE TASTE DRÜCKEN. ESC BRICHT AB",
    "press_button": "KNOPF DRÜCKEN",
    "press_button_help": "NEUEN KNOPF DRÜCKEN. ESC BRICHT AB",
    "no_gamepad": "KEIN GAMEPAD",
    "no_gamepad_help": "GAMEPAD ANSCHLIEßEN, UM ES ZU BELEGEN",
    "analog_stick": "ANALOGSTICK",
    "classic": "KLASSISCH",
    "analog_classic_help": "EINE RICHTUNG AB EINEM DRITTEL DES STICKWEGS",
    "analog_off_help": "STICK WIRD IGNORIERT: NUR STEUERKREUZ",
    "vibration": "VIBRATION",
    "vibration_help": "VIBRATION DER DUAL-SHOCK-VERSION (XINPUT-GAMEPADS)",
    "output": "AUSGABE",
    "output_help": "MONO LEGT DIE MUSIK IN DIE MITTE",
    "music_volume": "MUSIKLAUTSTÄRKE",
    "music_volume_help": "DIE MUSIK DER RÄUME",
    "sound_volume": "TONLAUTSTÄRKE",
    "sound_volume_help": "EFFEKTE UND STIMMEN",
    "soundtrack": "MUSIKVERSION",
    "soundtrack_help": "DIE MUSIK EINER ANDEREN VERSION",
    "soundtrack_missing_help": "WEITERE MUSIK MIT DEM LAUNCHER INSTALLIEREN",
    "dual_shock_movies": "DUAL-SHOCK-VIDEOS",
    "dual_shock_movies_help": "DIE VIDEOS DER DUAL-SHOCK-VERSION MIT IHRER MUSIK",
    "changes_at_once_help": "ÄNDERUNGEN GELTEN SOFORT",
    "game_mode": "SPIELMODUS",
    "game_mode_help": "DIE GESPIELTE VERSION. NEUSTART NÖTIG",
    "language": "SPRACHE",
    "language_help": "SPRACHE DER TEXTE. NEUSTART NÖTIG",
    "ps1_credits": "PS1-ABSPANN",
    "ps1_credits_help": "DER ABSPANN DER PS1 ZUM ENDE",
    "ps1_credits_dc_help": "IM DIRECTOR'S CUT IMMER AN",
    "ps1_credits_missing_help": "DIE DATEIEN DES PS1-ABSPANNS SIND NICHT INSTALLIERT",
    "ps1_subtitles": "PS1-UNTERTITEL",
    "ps1_subtitles_help": "JAPANISCHE UNTERTITEL IM PROLOG",
    "ps1_subtitles_missing_help": "DIE UNTERTITEL SIND NICHT INSTALLIERT",
    "skip_fmv": "VIDEOS ÜBERSPRINGEN",
    "skip_fmv_help": "ALLE VIDEOS KÖNNEN ÜBERSPRUNGEN WERDEN",
    "battle_game_help": "BIETET DAS BATTLE GAME DES SATURN AN (EXTRA)",
    "battle_game_missing_help": "DIE SATURN-DATEIEN SIND NICHT INSTALLIERT",
    "western_difficulty": "US-SCHWIERIGKEIT",
    "western_difficulty_help": "PS1-USA-REGELN IN ORIGINAL UND DC (NICHT IM TRAINING)",
    "hd_mode": "HD-MODUS",
    "hd_mode_help": "HD-HINTERGRÜNDE, -TEXTUREN UND -SCHRIFTEN. NEUSTART NÖTIG",
    "apply_restart": "ANWENDEN UND NEU STARTEN",
    "apply_restart_help": "STARTET DAS SPIEL MIT DEN NEUEN EINSTELLUNGEN NEU",
    "restarting": "NEUSTART...",
    "needs_restart": "DIESE ÄNDERUNG BRAUCHT EINEN NEUSTART",
    "outfits_weapons": "KOSTÜME / WAFFEN",
    "no_outfit_help": "NOCH KEIN ANDERES KOSTÜM FREI",
    "outfit_default": "STANDARD",
    "outfit_alternate": "ALTERNATIV",
    "bonus_weapon_help": "LIEGT BEI EINEM NEUEN SPIEL IN DER KISTE",
    "no_weapon": "NOCH KEINE WAFFE FREI"
  }
})json";

const char kDeBattle[] = R"json({
  "score": "PUNKTE",
  "ranking": "RANGLISTE",
  "name_chris": "CHRIS",
  "name_jill": "JILL",
  "life": "LEBEN",
  "clear_time": "ZEIT",
  "rank": "RANG",
  "save_question": "SPEICHERN",
  "continue_question": "WEITERSPIELEN",
  "yes": "JA",
  "no": "NEIN",
  "stage_clear": "ABSCHNITT GESCHAFFT!"
})json";

const char kDeMessages[] = R"json({
  "messages": [
    null, null, null, null, null, null, null, null, null, null, null, null, null, null, null, null,
    null, null, null, null, null, null, null, null, null, null, null, null, null, null, null, null,
    "Sie können Ihren Spielstand\nhiermit abspeichern.{page}Möchten Sie abspeichern?{yesno}{x:00 01 00}",
    null, null, null, null, null, null, null, null, null, null, null, null, null, null, null,
    null, null, null, null, null, null, null, null, null, null, null, null, null, null, null,
    "Sie müssen alle\nGegner besiegen{page:48}und die mysteriöse\nZone betreten.{end:48}"
  ]
})json";

const char kDeDescriptions[] = R"json({
  "descriptions": [
    null, null, null, null, null, null, null, null, null, null, null, null, null, null, null, null,
    null, null, null, null, null, null, null, null, null, null, null, null, null, null, null, null,
    null, null, null, null, null, null, null, null, null, null, null, null, null, null, null, null,
    null, null, null, null, null, null, null, null, null, null, null, null, null, null, null, null,
    null, null, null, null, null, null, null, null, null, null, null, null, null,
    "Eine Maschinenpistole.\nMit 9mm-Munition geladen.",
    "Ein leichtes, vollautomatisches\nMaschinengewehr."
  ]
})json";

}  // namespace

const std::vector<LanguageFile>& languageText(Lang lang) {
    static const std::vector<LanguageFile> kNone;
    static const std::vector<LanguageFile> kFrench = {
        {"globals/title.json", kFrTitle, false},
        {"globals/save.json", kFrSave, false},
        {"globals/prompts.json", kFrPrompts, false},
        {"globals/options.json", kFrOptions, false},
        {"globals/battle.json", kFrBattle, false},
        {"globals/messages.json", kFrMessages, false},
        {"items/descriptions.json", kFrDescriptions, false},
        {"items/dc/descriptions.json", kFrDescriptions, true},
    };
    static const std::vector<LanguageFile> kGerman = {
        {"globals/title.json", kDeTitle, false},
        {"globals/save.json", kDeSave, false},
        {"globals/prompts.json", kDePrompts, false},
        {"globals/options.json", kDeOptions, false},
        {"globals/battle.json", kDeBattle, false},
        {"globals/messages.json", kDeMessages, false},
        {"items/descriptions.json", kDeDescriptions, false},
        {"items/dc/descriptions.json", kDeDescriptions, true},
    };
    return lang == Lang::French ? kFrench : lang == Lang::German ? kGerman : kNone;
}

}  // namespace re1
