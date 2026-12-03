#include "debug_localization.hpp"
#include "aot_runtime.hpp"
#include <array>

namespace cm::aot {
std::string_view debug_text(unsigned language, DebugText text) {
    if (text >= DebugText::force_free_signing) {
        // English, US English, French, German, Italian, Spanish, Danish, Dutch, Norwegian, Portuguese and Swedish.
        // "God Mode" (the menu and its modal) is the same in every language; it lives in the table further down.
        static constexpr std::array<std::array<std::string_view, 11>, unsigned(DebugText::toast_contracts_extended) - unsigned(DebugText::force_free_signing) + 1> words{{
            {"Force Free Agent Signing", "Force Free Agent Signing", "Forcer la signature d'un libre", "Vertragslosen Spieler erzwingen",
             "Forza ingaggio svincolato", "Forzar fichaje de libre", "Tving kontraktl\370s spiller", "Transfervrije speler afdwingen",
             "Tving kontraktl\370s spiller", "For\347ar Assinar Livre", "Tvinga kontraktsl\366s spelare"},
            {"Move Player", "Move Player", "D\351placer le joueur", "Spieler verschieben", "Sposta giocatore", "Mover jugador",
             "Flyt spiller", "Speler verplaatsen", "Flytt spiller", "Mover Jogador", "Flytta spelare"},
            {"Move to...", "Move to...", "D\351placer vers...", "Verschieben nach...", "Sposta a...", "Mover a...",
             "Flyt til...", "Verplaats naar...", "Flytt til...", "Mover para...", "Flytta till..."},
            {"Add team", "Add team", "Ajouter un club", "Team hinzuf\374gen", "Aggiungi squadra", "A\361adir equipo",
             "Tilf\370j hold", "Team toevoegen", "Legg til lag", "Adicionar time", "L\344gg till lag"},
            {"Nation", "Nation", "Nation", "Nation", "Nazione", "Naci\363n", "Nation", "Land", "Nasjon", "Na\347\343o", "Nation"},
            {"Continent", "Continent", "Continent", "Kontinent", "Continente", "Continente", "Kontinent", "Continent", "Kontinent", "Continente", "Kontinent"},
            {"Search", "Search", "Rechercher", "Suchen", "Cerca", "Buscar", "S\370g", "Zoeken", "S\370k", "Buscar", "S\366k"},
            {"Club", "Club", "Club", "Verein", "Club", "Club", "Klub", "Club", "Klubb", "Clube", "Klubb"},
            {"Reputation", "Reputation", "R\351putation", "Ansehen", "Reputazione", "Reputaci\363n", "Omd\370mme", "Reputatie", "Omd\370mme", "Reputa\347\343o", "Rykte"},
            {"Control", "Control", "Contr\364le", "Kontrolle", "Controllo", "Control", "Kontrol", "Besturing", "Kontroll", "Controle", "Kontroll"},
            {"Human", "Human", "Humain", "Mensch", "Umano", "Humano", "Menneske", "Mens", "Menneske", "Humano", "M\344nniska"},
            {"CPU", "CPU", "Ordinateur", "Computer", "CPU", "CPU", "Computer", "Computer", "Datamaskin", "CPU", "Dator"},
            {"Current club", "Current club", "Club actuel", "Aktueller Verein", "Club attuale", "Club actual", "Nuv\346rende klub", "Huidige club", "N\345v\346rende klubb", "Clube atual", "Nuvarande klubb"},
            {"National team", "National team", "S\351lection", "Nationalmannschaft", "Nazionale", "Selecci\363n", "Landshold", "Nationaal team", "Landslag", "Sele\347\343o", "Landslag"},
            {"Select", "Select", "Choisir", "Ausw\344hlen", "Seleziona", "Elegir", "V\346lg", "Kiezen", "Velg", "Selecionar", "V\344lj"},
            {"No clubs in this nation", "No clubs in this nation", "Aucun club dans cette nation", "Keine Vereine in dieser Nation",
             "Nessun club in questa nazione", "No hay clubes en esta naci\363n", "Ingen klubber i denne nation", "Geen clubs in dit land",
             "Ingen klubber i denne nasjonen", "Nenhum clube nesta na\347\343o", "Inga klubbar i denna nation"},
            {"No club matches the search", "No club matches the search", "Aucun club ne correspond", "Kein Verein passt zur Suche",
             "Nessun club corrisponde", "Ning\372n club coincide", "Ingen klub matcher s\370gningen", "Geen club komt overeen",
             "Ingen klubb passer s\370ket", "Nenhum clube corresponde \340 busca", "Ingen klubb matchar s\366kningen"},
            {"Type to search by club name", "Type to search by club name", "Tapez un nom de club", "Vereinsnamen eingeben", "Digita il nome del club",
             "Escribe el nombre del club", "Skriv klubnavn", "Typ een clubnaam", "Skriv klubbnavn", "Digite o nome do clube", "Skriv klubbnamn"},
            {"Choose a club", "Choose a club", "Choisissez un club", "Verein ausw\344hlen", "Scegli un club", "Elige un club",
             "V\346lg en klub", "Kies een club", "Velg en klubb", "Escolha um clube", "V\344lj en klubb"},
            {"This move is not allowed", "This move is not allowed", "Ce transfert n'est pas permis", "Dieser Wechsel ist nicht erlaubt",
             "Questo trasferimento non \350 consentito", "Este traslado no est\341 permitido", "Dette skifte er ikke tilladt",
             "Deze overstap is niet toegestaan", "Dette skiftet er ikke tillatt", "Esta mudan\347a n\343o \351 permitida",
             "Det h\344r flytten \344r inte till\345ten"},
            {"Players recovered and happy!", "Players recovered and happy!", "Joueurs r\351cup\351r\351s et heureux !",
             "Spieler erholt und gl\374cklich!", "Giocatori recuperati e felici!", "\241Jugadores recuperados y felices!",
             "Spillere restitueret og glade!", "Spelers hersteld en gelukkig!", "Spillere restituert og forn\370yde!",
             "Jogadores recuperados e felizes!", "Spelare \345terst\344llda och n\366jda!"},
            {"All contracts renewed for +1 year!", "All contracts renewed for +1 year!", "Tous les contrats prolong\351s d'un an !",
             "Alle Vertr\344ge um 1 Jahr verl\344ngert!", "Tutti i contratti rinnovati di 1 anno!",
             "\241Todos los contratos renovados por +1 a\361o!", "Alle kontrakter forl\346nget med 1 \345r!",
             "Alle contracten met 1 jaar verlengd!", "Alle kontrakter fornyet med 1 \345r!",
             "Todos os contratos renovados por +1 ano!", "Alla kontrakt f\366rl\344ngda med 1 \345r!"}}};
        return words[unsigned(text) - unsigned(DebugText::force_free_signing)][language < 11 ? language : 0];
    }
    if (text == DebugText::force_staff_signing) {
        static constexpr std::array<std::string_view, 11> labels{
            "Force Staff Signing", "Force Staff Signing", "Forcer la signature", "Verpflichtung erzwingen",
            "Forza ingaggio", "Forzar fichaje", "Tving kontrakt", "Contract afdwingen",
            "Tving signering", "For\347ar Assinar", "Tvinga kontrakt"};
        return labels[language < labels.size() ? language : 0];
    }
    if (text == DebugText::recover_player) {
        static constexpr std::array<std::string_view, 11> labels{
            "Recover Player", "Recover Player", "R\351cup\351rer le joueur", "Spieler wiederherstellen",
            "Recupera giocatore", "Recuperar jugador", "Gendan spiller", "Speler herstellen",
            "Gjenopprett spiller", "Recuperar Jogador", "\305terst\344ll spelare"};
        return labels[language < labels.size() ? language : 0];
    }
    if (text == DebugText::remove_unhappiness) {
        static constexpr std::array<std::string_view, 11> labels{
            "Remove Unhappiness", "Remove Unhappiness", "Supprimer le m\351contentement", "Unzufriedenheit beseitigen",
            "Rimuovi insoddisfazione", "Eliminar insatisfacci\363n", "Fjern utilfredshed", "Ontevredenheid wegnemen",
            "Fjern misn\370ye", "Remover Insatisfa\347\365es", "Ta bort missn\366je"};
        return labels[language < labels.size() ? language : 0];
    }
    if (text >= DebugText::group_squad) {
        // The Debugging Options screen's group headings and footer buttons. English, US English, French,
        // German, Italian, Spanish, Danish, Dutch, Norwegian, Portuguese and Swedish.
        static constexpr std::array<std::array<std::string_view, 11>, 8> words{{
            {"Squad", "Squad", "Effectif", "Kader", "Rosa", "Plantilla", "Trup", "Selectie", "Tropp", "Elenco", "Trupp"},
            {"Player", "Player", "Joueur", "Spieler", "Giocatore", "Jugador", "Spiller", "Speler", "Spiller", "Jogador", "Spelare"},
            {"Contracts & Transfers", "Contracts & Transfers", "Contrats et transferts", "Vertr\344ge & Transfers",
             "Contratti e trasferimenti", "Contratos y fichajes", "Kontrakter og transfers", "Contracten en transfers",
             "Kontrakter og overganger", "Contratos e Transfer\352ncias", "Kontrakt och \366verg\345ngar"},
            {"Match", "Match", "Match", "Spiel", "Partita", "Partido", "Kamp", "Wedstrijd", "Kamp", "Partida", "Match"},
            {"Results", "Results", "R\351sultats", "Ergebnisse", "Risultati", "Resultados", "Resultater", "Resultaten",
             "Resultater", "Resultados", "Resultat"},
            {"All On", "All On", "Tout activer", "Alle ein", "Tutto attivo", "Activar todo", "Alle til", "Alles aan",
             "Alle p\345", "Ligar Tudo", "Alla p\345"},
            {"All Off", "All Off", "Tout d\351sactiver", "Alle aus", "Tutto disattivo", "Desactivar todo", "Alle fra",
             "Alles uit", "Alle av", "Desligar Tudo", "Alla av"},
            {"Page", "Page", "Page", "Seite", "Pagina", "P\341gina", "Side", "Pagina", "Side", "P\341gina", "Sida"}}};
        return words[unsigned(text) - unsigned(DebugText::group_squad)][language < 11 ? language : 0];
    }
    if (text == DebugText::club_rule_pair_hint) {
        static constexpr std::array<std::string_view, 11> labels{
            "Two listed teams: only Win vs Loss keeps the club rules.",
            "Two listed teams: only Win vs Loss keeps the club rules.",
            "Deux clubs : seule Victoire contre D\351faite conserve les r\350gles.",
            "Zwei Teams: Nur Sieg gegen Niederlage beh\344lt die Vereinsregeln bei.",
            "Due squadre: solo Vittoria contro Sconfitta mantiene le regole.",
            "Dos equipos: solo Victoria contra Derrota mantiene las reglas.",
            "To hold: Kun Sejr mod Nederlag bevarer klubreglerne.",
            "Twee teams: alleen Winst tegen Verlies behoudt de clubregels.",
            "To lag: Bare Seier mot Tap beholder klubbreglene.",
            "Dois times: s\363 Vit\363ria contra Derrota mant\351m as regras dos clubes.",
            "Tv\345 lag: bara Vinst mot F\366rlust beh\345ller klubbreglerna."};
        return labels[language < labels.size() ? language : 0];
    }
    if (text == DebugText::maximize_attributes) {
        static constexpr std::array<std::string_view, 11> labels{
            "Maximize Attributes", "Maximize Attributes", "Maximiser les attributs", "Attribute maximieren",
            "Massimizza attributi", "Maximizar atributos", "Maksimer egenskaber", "Eigenschappen maximaliseren",
            "Maksimer egenskaper", "Maximizar Atributos", "Maximera egenskaper"};
        return labels[language < labels.size() ? language : 0];
    }
    if (text == DebugText::call_up) {
        static constexpr std::array<std::string_view, 11> labels{
            "Call Up", "Call Up", "Convoquer", "Einberufen", "Convoca", "Convocar",
            "Udtag", "Oproepen", "Kall inn", "Convocar", "Ta ut"};
        return labels[language < labels.size() ? language : 0];
    }
    if (text == DebugText::all_draws) {
        static constexpr std::array<std::string_view, 11> labels{
            "All Draw", "All Draw", "Tous font match nul", "Alle spielen unentschieden",
            "Tutti pareggiano", "Todos empatan", "Alle spiller uafgjort", "Iedereen speelt gelijk",
            "Alle spiller uavgjort", "Todos Empatam", "Alla spelar oavgjort"};
        return labels[language < labels.size() ? language : 0];
    }
    if (text >= DebugText::toggle_options) {
        static constexpr std::array<std::array<std::string_view, 12>, 11> labels{{
            {"Enable/Disable Options", "Teams with Forced Results", "Add", "Remove", "Force Results", "Win", "Loss", "Yes", "No", "Back", "Previous", "Next"},
            {"Enable/Disable Options", "Teams with Forced Results", "Add", "Remove", "Force Results", "Win", "Loss", "Yes", "No", "Back", "Previous", "Next"},
            {"Activer/D\351sactiver", "Clubs aux r\351sultats forc\351s", "Ajouter", "Retirer", "Forcer les r\351sultats", "Victoire", "D\351faite", "Oui", "Non", "Retour", "Pr\351c\351dent", "Suivant"},
            {"Optionen ein/aus", "Teams mit festen Ergebnissen", "Hinzuf\374gen", "Entfernen", "Ergebnisse erzwingen", "Sieg", "Niederlage", "Ja", "Nein", "Zur\374ck", "Vorherige", "N\344chste"},
            {"Attiva/Disattiva opzioni", "Squadre con risultati forzati", "Aggiungi", "Rimuovi", "Forza risultati", "Vittoria", "Sconfitta", "S\354", "No", "Indietro", "Precedente", "Successivo"},
            {"Activar/Desactivar opciones", "Equipos con resultados forzados", "A\361adir", "Eliminar", "Forzar resultados", "Victoria", "Derrota", "S\355", "No", "Volver", "Anterior", "Siguiente"},
            {"Indstillinger til/fra", "Hold med tvungne resultater", "Tilf\370j", "Fjern", "Tving resultater", "Sejr", "Nederlag", "Ja", "Nej", "Tilbage", "Forrige", "N\346ste"},
            {"Opties aan/uit", "Teams met vaste resultaten", "Toevoegen", "Verwijderen", "Resultaten afdwingen", "Winst", "Verlies", "Ja", "Nee", "Terug", "Vorige", "Volgende"},
            {"Valg p\345/av", "Lag med tvungne resultater", "Legg til", "Fjern", "Tving resultater", "Seier", "Tap", "Ja", "Nei", "Tilbake", "Forrige", "Neste"},
            {"Ligar/Desligar Op\347\365es", "Times com Resultados For\347ados", "Adicionar", "Remover", "For\347ar Resultados", "Vit\363ria", "Derrota", "Sim", "N\343o", "Voltar", "Anterior", "Pr\363xima"},
            {"Alternativ p\345/av", "Lag med tvingade resultat", "L\344gg till", "Ta bort", "Tvinga resultat", "Vinst", "F\366rlust", "Ja", "Nej", "Tillbaka", "F\366reg\345ende", "N\344sta"}}};
        return labels[language < labels.size() ? language : 0][unsigned(text) - unsigned(DebugText::toggle_options)];
    }
    if (text == DebugText::force_purchase) {
        static constexpr std::array<std::string_view, 11> labels{
            "Force Purchase", "Force Purchase", "Forcer l'achat", "Kauf erzwingen",
            "Forza acquisto", "Forzar compra", "Gennemtving k\370b", "Aankoop afdwingen",
            "Tving kj\370p", "For\347ar Compra", "Tvinga k\366p"};
        return labels[language < labels.size() ? language : 0];
    }
    if (text == DebugText::match_results) return "Match Results";
    if (text == DebugText::draw) {
        // Shown in place of the fixture list's "v"; kept short for that column.
        static constexpr std::array<std::string_view, 11> draw{
            "Draw", "Draw", "Nul", "Remis", "Pari", "Empate", "Uafgjort", "Gelijk", "Uavgjort", "Empate", "Oavgjort"};
        return draw[language < draw.size() ? language : 0];
    }
    if (text == DebugText::lineup || text == DebugText::best_u23 || text == DebugText::b_team) {
        static constexpr std::array<std::array<std::string_view, 3>, 11> lineup{{
            {"Lineup", "Best U23", "B Team"},
            {"Lineup", "Best U23", "B Team"},
            {"Composition", "Meilleur U23", "\311quipe B"},
            {"Aufstellung", "Beste U23", "B-Team"},
            {"Formazione", "Migliori U23", "Squadra B"},
            {"Alineaci\363n", "Mejor sub-23", "Equipo B"},
            {"Opstilling", "Bedste U23", "B-hold"},
            {"Opstelling", "Beste U23", "B-team"},
            {"Laguttak", "Beste U23", "B-lag"},
            {"Escala\347\343o", "Melhor Sub-23", "Time B"},
            {"Laguppst\344llning", "B\344sta U23", "B-lag"}}};
        const unsigned column = unsigned(text) - unsigned(DebugText::lineup);
        return lineup[language < lineup.size() ? language : 0][column];
    }
    if (text == DebugText::extend_all_contracts) {
        static constexpr std::array<std::string_view, 11> labels{
            "Extend All Contracts by 1 Year", "Extend All Contracts by 1 Year",
            "Prolonger tous les contrats d'un an", "Alle Vertr\344ge um 1 Jahr verl\344ngern",
            "Rinnova tutti i contratti di 1 anno", "Renovar todos los contratos por 1 a\361o",
            "Forl\346ng alle kontrakter med 1 \345r", "Alle contracten met 1 jaar verlengen",
            "Forny alle kontrakter med 1 \345r", "Renovar Todos os Contratos por 1 Ano",
            "F\366rl\344ng alla kontrakt med 1 \345r"};
        return labels[language < labels.size() ? language : 0];
    }
    if (text == DebugText::options_sidebar) return "God Mode";  // the same in every language
    static constexpr std::array<std::array<std::string_view, 6>, 11> extra{{
        {"Underdogs Win", "Underdogs Win MAX", "God Mode", "Repeat Goal", "Red Cards (3/4)", "Injuries (5/6)"},
        {"Underdogs Win", "Underdogs Win MAX", "God Mode", "Repeat Goal", "Red Cards (3/4)", "Injuries (5/6)"},
        {"Les outsiders gagnent", "Outsiders gagnent MAX", "God Mode", "R\351p\351ter le but", "Cartons rouges (3/4)", "Blessures (5/6)"},
        {"Au\337enseiter gewinnen", "Au\337enseiter gewinnen MAX", "God Mode", "Tor wiederholen", "Rote Karten (3/4)", "Verletzungen (5/6)"},
        {"Vincono gli sfavoriti", "Sfavoriti vincono MAX", "God Mode", "Ripeti gol", "Espulsioni (3/4)", "Infortuni (5/6)"},
        {"Ganan los modestos", "Ganan los modestos MAX", "God Mode", "Repetir gol", "Tarjetas rojas (3/4)", "Lesiones (5/6)"},
        {"Underdogs vinder", "Underdogs vinder MAX", "God Mode", "Gentag m\345l", "R\370de kort (3/4)", "Skader (5/6)"},
        {"Underdogs winnen", "Underdogs winnen MAX", "God Mode", "Doelpunt herhalen", "Rode kaarten (3/4)", "Blessures (5/6)"},
        {"Underdoger vinner", "Underdoger vinner MAX", "God Mode", "Gjenta m\345l", "R\370de kort (3/4)", "Skader (5/6)"},
        {"Zebras Vencem", "Zebras Vencem MAX", "God Mode", "Repetir Gol", "Expuls\365es (3/4)", "Les\365es (5/6)"},
        {"Underdogs vinner", "Underdogs vinner MAX", "God Mode", "Upprepa m\345l", "R\366da kort (3/4)", "Skador (5/6)"},
    }};
    if (text >= DebugText::underdogs)
        return extra[language < extra.size() ? language : 0][unsigned(text) - unsigned(DebugText::underdogs)];
    // English, US English, French, German, Italian, Spanish, Danish,
    // Dutch, Norwegian, Portuguese and Swedish, as in the original language menu. The `debugging` column (the squad
    // and fixture menu's button, once "Debugging") is "God Mode" in every language, like the options screen's.
    static constexpr std::array<std::array<std::string_view, 12>, 11> labels{{
        {"Best XI", "Add Goal", "Goal", "On", "Off", "Recover", "Extend Contract by 1 Year", "Cancel Sale", "Remove Release Clause", "God Mode", "Recover Players", "Play for Free"},
        {"Best XI", "Add Goal", "Goal", "On", "Off", "Recover", "Extend Contract by 1 Year", "Cancel Sale", "Remove Release Clause", "God Mode", "Recover Players", "Play for Free"},
        {"Meilleur onze", "Ajouter un but", "But", "Activ\xe9", "D\xe9sactiv\xe9", "Soigner", "Prolonger le contrat d'un an", "Annuler la vente", "Retirer la clause lib\xe9ratoire", "God Mode", "R\xe9" "cup\xe9rer les joueurs", "Jouer gratuitement"},
        {"Beste Elf", "Tor hinzuf\xfcgen", "Tor", "Ein", "Aus", "Heilen", "Vertrag um 1 Jahr verl\xe4ngern", "Verkauf abbrechen", "Ausstiegsklausel entfernen", "God Mode", "Spieler wiederherstellen", "Kostenlos spielen"},
        {"Migliori 11", "Aggiungi gol", "Gol", "Attivo", "Disattivo", "Recupera", "Rinnova contratto di 1 anno", "Annulla vendita", "Rimuovi clausola rescissoria", "God Mode", "Recupera giocatori", "Gioca gratis"},
        {"Mejor once", "A\xf1" "adir gol", "Gol", "Activado", "Desactivado", "Recuperar", "Renovar contrato por 1 a\xf1o", "Cancelar venta", "Eliminar cl\xe1usula de rescisi\xf3n", "God Mode", "Recuperar jugadores", "Jugar gratis"},
        {"Bedste 11", "Tilf\xf8j m\xe5l", "M\xe5l", "Til", "Fra", "Restituer", "Forl\xe6ng kontrakt med 1 \xe5r", "Annuller salg", "Fjern frik\xf8" "bsklausul", "God Mode", "Gendan spillere", "Spil gratis"},
        {"Beste elf", "Doelpunt toevoegen", "Doelpunt", "Aan", "Uit", "Herstellen", "Contract met 1 jaar verlengen", "Verkoop annuleren", "Afkoopclausule verwijderen", "God Mode", "Spelers herstellen", "Gratis spelen"},
        {"Beste 11", "Legg til m\xe5l", "M\xe5l", "P\xe5", "Av", "Restituer", "Forny kontrakten med 1 \xe5r", "Avbryt salg", "Fjern utkj\xf8psklausul", "God Mode", "Gjenopprett spillere", "Spill gratis"},
        {"Melhor 11", "Adicionar Gol", "Gol", "Ligado", "Desligado", "Recuperar", "Renovar Contrato por 1 Ano", "Cancelar Venda", "Remover Cl\xe1usula de Venda", "God Mode", "Recuperar jogadores", "Jogar de Gra\xe7" "a"},
        {"B\xe4sta elvan", "L\xe4gg till m\xe5l", "M\xe5l", "P\xe5", "Av", "\xc5terst\xe4ll", "F\xf6rl\xe4ng kontraktet med 1 \xe5r", "Avbryt f\xf6rs\xe4ljning", "Ta bort utk\xf6psklausul", "God Mode", "\xc5terst\xe4ll spelare", "Spela gratis"},
    }};
    return labels[language < labels.size() ? language : 0][static_cast<unsigned>(text)];
}

std::string_view debug_text(const State& s, DebugText text) {
    return debug_text(s.memory.read<1>(s.r<4>(8) - 0x35ac), text);
}
}
