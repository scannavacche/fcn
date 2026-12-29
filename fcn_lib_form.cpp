#include "fcn_lib_form.h"
#include "fcn_lib_jl_files.h"
#include "fcn_lib_jl_k.h"

#include "gn_form_runner.h"
#include "gn_idle.h"
#include "gn_terminal.h"

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <limits>
#include <cmath>
#include <sstream>
#include <string>
#include <vector>

constexpr std::size_t F1_SAMPLE_FIELD_COUNT = 2;  // 3. aggiungi il conteggio
constexpr std::size_t F2_DERIV_FIELD_COUNT = 2;
constexpr std::size_t F2_NORME_FIELD_COUNT = 2;
constexpr std::size_t F3_SVD_TEST_FIELD_COUNT = 2;
constexpr std::size_t F3_SVD_FIELD_COUNT = 2;
constexpr std::size_t F3_SVD_PCA_FIELD_COUNT = 4;


namespace fcn_form 
{

    /*
    * Policy lineare condivisa dai primi due form FCN.
    * Non appartiene al runner GN: e' soltanto una rotta disponibile che
    * ciascun form specifico puo' scegliere, sostituire o abbandonare.
    */
    GnFormChangeResult change_linear(
        GnEntryCommand command,
        GnFormContext& context)
    {
        const std::size_t maxlab = context.field_count;

        switch (command) {
            case GN_ENTRY_ENTER:
            case GN_ENTRY_CTRL_ENTER:
            case GN_ENTRY_TAB:
            case GN_ENTRY_DOWN:
            case GN_ENTRY_RIGHT:
            case GN_ENTRY_PAGE_DOWN:
            case GN_ENTRY_CTRL_DOWN:
            case GN_ENTRY_CTRL_RIGHT:
            case GN_ENTRY_CTRL_PAGE_DOWN:
                context.lab = (context.lab + 1) % maxlab;
                return GN_FORM_CHANGE_CONTINUE;

            case GN_ENTRY_SHIFT_TAB:
            case GN_ENTRY_UP:
            case GN_ENTRY_LEFT:
            case GN_ENTRY_PAGE_UP:
            case GN_ENTRY_CTRL_UP:
            case GN_ENTRY_CTRL_LEFT:
            case GN_ENTRY_CTRL_PAGE_UP:
                context.lab = (context.lab + maxlab - 1) % maxlab;
                return GN_FORM_CHANGE_CONTINUE;

            case GN_ENTRY_HOME:
            case GN_ENTRY_CTRL_HOME:
                context.lab = 0;
                return GN_FORM_CHANGE_CONTINUE;

            case GN_ENTRY_END:
            case GN_ENTRY_CTRL_END:
                context.lab = maxlab - 1;
                return GN_FORM_CHANGE_CONTINUE;

            case GN_ENTRY_F1:
                return GN_FORM_CHANGE_HELP;

            case GN_ENTRY_F10:
                return GN_FORM_CHANGE_ACCEPT;

            case GN_ENTRY_ESCAPE:
                return GN_FORM_CHANGE_CANCEL;

            default:
                gn_screen_beep();
                return GN_FORM_CHANGE_CONTINUE;
        }
    }

    void write(
        int row,
        int column,
        const std::string& text,
        int available_columns,
        GnScreenRole role = GN_SCREEN_NORMAL)
    {
        if (row < 1 || column < 1 || available_columns < 1) return;

        const std::size_t maximum =
            static_cast<std::size_t>(available_columns);
        const std::string shown =
            text.size() <= maximum ? text : text.substr(0, maximum);

        gn_screen_move(row, column);
        gn_screen_set_role(role);
        gn_screen_write(shown.c_str());
        gn_screen_set_role(GN_SCREEN_NORMAL);
    }

    void separator(int row, int columns)
    {
        if (row <= 0 || columns < 2) return;
        fcn_form::write(row, 1, std::string(columns - 1, '-'), columns - 1);
    }

    std::string field_value(const std::string& value, std::size_t width)
    {
        if (value.size() >= width) return value.substr(0, width);
        return std::string(width - value.size(), ' ') + value;
    }

    void clear_pending_stdin()
    {
        if (std::cin.fail()) {
            std::cin.clear();
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        }

        const std::streamsize available = std::cin.rdbuf()->in_avail();
        if (available > 0) {
            std::cin.ignore(available, '\n');
        }
    }

    void wait_report()
    {
        std::cout << "\nPremi INVIO per tornare ai parametri...";
        clear_pending_stdin();
        std::cin.get();
        clear_pending_stdin();
    }

} // namespace fcn_form

namespace f1_sample_form {

    // 4. prepara i campi
    bool prepare(GnFormContext& context, void*)
    {
        if (!context.fields || !context.values ||
            context.field_count != F1_SAMPLE_FIELD_COUNT)
            return false;

        const int col = std::min(
            45, std::max(35, context.layout.terminal_columns - 11));

        const int row = context.layout.viewport.top + 4;

        // Prima definiamo i campi
        context.fields[0] = GnEntrySpec{
            row, col,
            GN_FIELD_BOUNDED_NATURAL,
            3, 1.0, 255.0, 1,
            context.layout.echo_row
        };

        context.fields[1] = GnEntrySpec{
            row + 2, col,
            GN_FIELD_BOUNDED_NATURAL,
            3, 2.0, 500.0, 1,
            context.layout.echo_row
        };

        // Poi li allineiamo sul bordo destro comune
        const int max_length = std::max(
            static_cast<int>(context.fields[0].length),
            static_cast<int>(context.fields[1].length));

        const int right_col = col + max_length - 1;

        for (std::size_t i = 0; i < context.field_count; ++i)
            context.fields[i].column =
                right_col - static_cast<int>(context.fields[i].length) + 1;

        return true;
    }

    // 5a. Scrivi maschera
    
    
    void mask(const GnFormContext& context, void*)
    {
        const auto& layout = context.layout;
        const int width = std::max(1, layout.terminal_columns - 1);

        gn_screen_clear();
        gn_screen_cursor_visible(0);

        // Banda superiore
        fcn_form::write(
            layout.header_top, 1,
            " Campionamento e matrici di Gram ",
            width, GN_SCREEN_TITLE);

        fcn_form::write(
            layout.header_top + 1, 3,
            "Confronto delle matrici di Gram con diversi campionamenti",
            width - 3);

        fcn_form::separator(
            layout.top_separator_row, layout.terminal_columns);

        // Descrizione all'interno della viewport
        fcn_form::write(
            layout.viewport.top, 3,
            "Impostare il numero di funzioni base K e di nodi N.",
            width - 3);

        fcn_form::separator(
            layout.bottom_separator_row, layout.terminal_columns);

        fcn_form::separator(
            layout.status_separator_row, layout.terminal_columns);
    }

    // 5b. e scrivi Help

    void help(const GnFormContext& context, void*)
    {
        const std::vector<std::string> lines = {
            "F1 HELP - Campionamento e matrici di Gram",
            "",
            "Costruzione e confronto di matrici di Gram",
            "ottenute con differenti campionamenti.",
            "",
            "Parametri:",
            "  K: numero di funzioni base [1..255]",
            "  N: numero di nodi [2..500]",
            "",
            "La procedura costruisce quattro matrici",
            "di Gram e ne visualizza i risultati.",
            "",
            "F10 esegue il calcolo.",
            "ESC ritorna al menu.",
            "",
            "F1, ENTER oppure ESC: ritorno ai parametri"
        };

        gn_screen_clear();
        gn_screen_cursor_visible(0);

        const int width =
            std::max(1, context.layout.terminal_columns - 1);

        int row = 1;

        for (const auto& line : lines) {
            if (row >= context.layout.terminal_rows)
                break;

            fcn_form::write(
                row, line.empty() ? 1 : 2,
                line,
                line.empty() ? width : width - 2,
                row == 1 ? GN_SCREEN_TITLE : GN_SCREEN_NORMAL);

            ++row;
        }

        gn_screen_flush();

        for (;;) {
            GnKeyEvent event{};
            const GnPollResult result = gn_pump_once(&event);

            if (result == GN_POLL_EMPTY) {
                gn_cooperative_pause();
                continue;
            }

            if (result == GN_POLL_ERROR ||
                event.code == GN_KEY_F1 ||
                event.code == GN_KEY_ENTER ||
                event.code == GN_KEY_ESCAPE)
                return;

            gn_screen_beep();
        }
    }


    // 6a. Disegna 
    void render(const GnFormContext& context, void* user_data)
    {
        if (!context.fields || !context.values ||
            context.field_count != F1_SAMPLE_FIELD_COUNT ||
            context.lab >= context.field_count)
            return;

        // Disegna la struttura statica
        mask(context, user_data);

        // Etichette e suggerimenti dei campi
        static const char* labels[] = {
            "Numero funzioni base K",
            "Numero nodi N"
        };

        static const char* hints[] = {
            "K: numero di funzioni base [1..255]",
            "N: numero di nodi di campionamento [2..500]"
        };

        // Disegna i campi nelle posizioni fissate da prepare()
        for (std::size_t i = 0; i < context.field_count; ++i) {
            const auto& field = context.fields[i];

            fcn_form::write(
                field.row, 5,
                std::string(i == context.lab ? "> " : "  ") + labels[i],
                field.column - 6);

            fcn_form::write(
                field.row, field.column,
                fcn_form::field_value(
                    context.values[i], field.length),
                static_cast<int>(field.length),
                GN_SCREEN_FIELD);
        }

        // Riga dei messaggi
        gn_screen_clear_line(context.layout.echo_row);

        const int width =
            std::max(1, context.layout.terminal_columns - 1);

        // Suggerimento relativo al campo attivo
        fcn_form::write(
            context.layout.hint_row, 2,
            hints[context.lab],
            width - 2, GN_SCREEN_MESSAGE);

        // Barra dei comandi
        fcn_form::write(
            context.layout.status_top, 2,
            "ESC Menu        F1 Help        F10 Esegui",
            width - 2, GN_SCREEN_STATUS);

        // Eventuali messaggi di errore
        if (!context.message.empty()) {
            fcn_form::write(
                context.layout.echo_row, 2,
                context.message,
                width - 2, GN_SCREEN_ERROR);
        }

        gn_screen_flush();
    }

    // 6b. e naviga
    GnFormChangeResult change(
        GnEntryCommand command,
        GnFormContext& context,
        void*)
    {
        return fcn_form::change_linear(command, context);
    }

    // 7. Prompt 

    bool prompt(F1SampleParams& params)
    {
        // 1. Valori iniziali degli ENTRY
        std::string values[F1_SAMPLE_FIELD_COUNT] = {
            std::to_string(params.K),
            std::to_string(params.N)
        };

        // 2. Configurazione della sessione
        GnFormRunSpec spec;

        spec.layout_options.header_rows = 2;
        spec.layout_options.top_separator = true;
        spec.layout_options.bottom_separator = true;
        spec.layout_options.hint_line = true;
        spec.layout_options.echo_line = true;
        spec.layout_options.status_rows = 1;
        spec.layout_options.min_viewport_rows = 10;
        spec.layout_options.min_viewport_columns = 72;

        // 3. Dati e callback
        spec.values = values;
        spec.field_count = F1_SAMPLE_FIELD_COUNT;

        spec.prepare = prepare;
        spec.render = render;
        spec.change = change;
        spec.help = help;

        // 4. Esecuzione del form
        const GnFormRunResult result = gn_form_run_session(spec);

        // 5. Restituzione dei parametri confermati
        if (result == GN_FORM_RUN_ACCEPT) {
            params.K = std::stoi(values[0]);
            params.N = std::stoi(values[1]);
            return true;
        }

        if (result == GN_FORM_RUN_ERROR)
            std::cerr << "Impossibile aprire il form Gram.\n";

        return false;
    }
}

namespace f1_pair_form
{
    constexpr std::size_t FIELD_COUNT = 2;

    struct Field {
        const char* label;
        const char* hint;
        GnFieldType type;
        std::size_t length;
        double minimum;
        double maximum;
    };

    struct Config {
        const char* title;
        const char* subtitle;
        const char* description;
        const char* explanation;
        Field fields[FIELD_COUNT];
    };

    void mask(const GnFormContext& ctx, void* data)
    {
        const auto& cfg = *static_cast<Config*>(data);
        const auto& l = ctx.layout;
        const int width = std::max(1, l.terminal_columns - 1);

        gn_screen_clear();
        gn_screen_cursor_visible(0);

        fcn_form::write(l.header_top, 1, cfg.title,
                        width, GN_SCREEN_TITLE);
        fcn_form::write(l.header_top + 1, 3, cfg.subtitle,
                        width - 3);
        fcn_form::separator(l.top_separator_row, l.terminal_columns);
        fcn_form::write(l.viewport.top, 3, cfg.description,
                        width - 3);
        fcn_form::separator(l.bottom_separator_row, l.terminal_columns);
        fcn_form::separator(l.status_separator_row, l.terminal_columns);
    }

    bool prepare(GnFormContext& ctx, void* data)
    {
        if (!ctx.fields || !ctx.values ||
            ctx.field_count != FIELD_COUNT || !data)
            return false;

        const auto& cfg = *static_cast<Config*>(data);
        const int col = std::min(
            48, std::max(35, ctx.layout.terminal_columns - 12));
        const int row = ctx.layout.viewport.top + 4;

        for (std::size_t i = 0; i < FIELD_COUNT; ++i) {
            const auto& f = cfg.fields[i];
            ctx.fields[i] = GnEntrySpec{
                row + 2 * static_cast<int>(i), col,
                f.type, f.length,
                f.minimum, f.maximum,
                1, ctx.layout.echo_row
            };
        }

        // Convenzione GRIMM: bordo destro comune.
        const auto max_length = std::max(
            ctx.fields[0].length, ctx.fields[1].length);
        const int right_col = col + static_cast<int>(max_length) - 1;

        for (auto i = std::size_t{0}; i < FIELD_COUNT; ++i)
            ctx.fields[i].column =
                right_col - static_cast<int>(ctx.fields[i].length) + 1;

        return true;
    }

    void render(const GnFormContext& ctx, void* data)
    {
        if (!data || !ctx.fields || !ctx.values ||
            ctx.field_count != FIELD_COUNT || ctx.lab >= FIELD_COUNT)
            return;

        const auto& cfg = *static_cast<Config*>(data);
        mask(ctx, data);

        for (std::size_t i = 0; i < FIELD_COUNT; ++i) {
            const auto& f = ctx.fields[i];

            fcn_form::write(
                f.row, 5,
                std::string(i == ctx.lab ? "> " : "  ") +
                    cfg.fields[i].label,
                f.column - 6);

            fcn_form::write(
                f.row, f.column,
                fcn_form::field_value(ctx.values[i], f.length),
                static_cast<int>(f.length),
                GN_SCREEN_FIELD);
        }

        gn_screen_clear_line(ctx.layout.echo_row);
        const int width = std::max(1, ctx.layout.terminal_columns - 1);

        fcn_form::write(ctx.layout.hint_row, 2,
                        cfg.fields[ctx.lab].hint,
                        width - 2, GN_SCREEN_MESSAGE);
        fcn_form::write(ctx.layout.status_top, 2,
                        "ESC Menu     F1 Help     F10 Esegui",
                        width - 2, GN_SCREEN_STATUS);

        if (!ctx.message.empty())
            fcn_form::write(ctx.layout.echo_row, 2,
                            ctx.message, width - 2, GN_SCREEN_ERROR);

        gn_screen_flush();
    }

    GnFormChangeResult change(
        GnEntryCommand command, GnFormContext& ctx, void*)
    {
        return fcn_form::change_linear(command, ctx);
    }

    void help(const GnFormContext& ctx, void* data)
    {
        const auto& cfg = *static_cast<Config*>(data);

        const std::vector<std::string> lines = {
            std::string("F1 HELP - ") + cfg.title,
            "",
            cfg.explanation,
            "",
            std::string("1. ") + cfg.fields[0].hint,
            std::string("2. ") + cfg.fields[1].hint,
            "",
            "F10 esegue il calcolo.",
            "ESC ritorna al menu.",
            "",
            "F1, ENTER oppure ESC: ritorno ai parametri"
        };

        gn_screen_clear();
        gn_screen_cursor_visible(0);
        const int width = std::max(1, ctx.layout.terminal_columns - 1);

        int row = 1;
        for (const auto& line : lines) {
            if (row > ctx.layout.terminal_rows) break;
            fcn_form::write(
                row, 2, line, width - 2,
                row == 1 ? GN_SCREEN_TITLE : GN_SCREEN_NORMAL);
            ++row;
        }
        gn_screen_flush();

        for (;;) {
            GnKeyEvent event{};
            const auto result = gn_pump_once(&event);

            if (result == GN_POLL_EMPTY) {
                gn_cooperative_pause();
                continue;
            }
            if (result == GN_POLL_ERROR ||
                event.code == GN_KEY_F1 ||
                event.code == GN_KEY_ENTER ||
                event.code == GN_KEY_ESCAPE)
                return;

            gn_screen_beep();
        }
    }

    bool validate(GnFormContext& ctx, void* data)
    {
        const auto& cfg = *static_cast<Config*>(data);

        for (std::size_t i = 0; i < FIELD_COUNT; ++i) {
            const auto& f = cfg.fields[i];
            const auto& value = ctx.values[i];

            if (value.empty()) {
                ctx.lab = i;
                ctx.message = "Il campo non puo' essere vuoto";
                return false;
            }

            // GN_FIELD_INTEGER consente il segno, ma non ha bounds.
            if (f.type == GN_FIELD_INTEGER) {
                try {
                    std::size_t consumed = 0;
                    const int n = std::stoi(value, &consumed);
                    if (consumed != value.size() ||
                        n < f.minimum || n > f.maximum) {
                        ctx.lab = i;
                        ctx.message = "Argomento fuori intervallo";
                        return false;
                    }
                } catch (const std::exception&) {
                    ctx.lab = i;
                    ctx.message = "Intero non valido";
                    return false;
                }
            }
        }
        return true;
    }

    bool run(Config& cfg, std::string (&values)[FIELD_COUNT])
    {
        GnFormRunSpec spec{};
        spec.layout_options.header_rows = 2;
        spec.layout_options.top_separator = true;
        spec.layout_options.bottom_separator = true;
        spec.layout_options.hint_line = true;
        spec.layout_options.echo_line = true;
        spec.layout_options.status_rows = 1;
        spec.layout_options.min_viewport_rows = 10;
        spec.layout_options.min_viewport_columns = 72;

        spec.values = values;
        spec.field_count = FIELD_COUNT;
        spec.user_data = &cfg;
        spec.prepare = prepare;
        spec.render = render;
        spec.change = change;
        spec.help = help;
        spec.validate = validate;

        const auto result = gn_form_run_session(spec);

        if (result == GN_FORM_RUN_ERROR)
            std::cerr << "Errore nella sessione FORM.\n";

        return result == GN_FORM_RUN_ACCEPT;
    }
}

namespace f1_taylor_exp_form
{
    bool prompt(F1TaylorParams& params)
    {
        static f1_pair_form::Config cfg{
            " Taylor - funzione esponenziale ",
            "Convergenza, accuratezza e confronto float/double",
            "Sviluppo di Taylor per exp(x)",
            "Confronto tra diversi centri dello sviluppo.",
            {
                {"Numero termini", "Termini: da 1 a 40",
                 GN_FIELD_BOUNDED_NATURAL, 2, 1, 40},
                {"Argomento x", "x: intero da -99 a 99",
                 GN_FIELD_INTEGER, 4, -99, 99}
            }
        };

        std::string values[2] = {
            std::to_string(params.n_terms),
            std::to_string(params.target_arg)
        };

        if (!f1_pair_form::run(cfg, values)) return false;
        params.n_terms = std::stoi(values[0]);
        params.target_arg = std::stoi(values[1]);
        return true;
    }
}

namespace f1_taylor_cos_form
{
    bool prompt(F1TaylorParams& params)
    {
        static f1_pair_form::Config cfg{
            " Taylor - funzione coseno ",
            "Errore dello sviluppo di Maclaurin",
            "Argomento espresso in gradi",
            "Confronto con cos(x) e riferimento a 30 gradi.",
            {
                {"Numero termini", "Termini: da 1 a 40",
                 GN_FIELD_BOUNDED_NATURAL, 2, 1, 40},
                {"Angolo (gradi)", "Angolo: da -360 a 360 gradi",
                 GN_FIELD_INTEGER, 4, -360, 360}
            }
        };

        std::string values[2] = {
            std::to_string(params.n_terms),
            std::to_string(params.target_arg)
        };

        if (!f1_pair_form::run(cfg, values)) return false;
        params.n_terms = std::stoi(values[0]);
        params.target_arg = std::stoi(values[1]);
        return true;
    }
}

namespace f1_prec_form
{
    bool prompt(F1PrecParams& params)
    {
        static f1_pair_form::Config cfg{
            " Precisione di macchina - IEEE 754 ",
            "Epsilon, arrotondamenti e somme ripetute",
            "Parametri per l'esperimento della somma",
            "Le prove sull'epsilon rimangono inalterate.",
            {
                {"Incremento", "Incremento: 0.001 .. 1",
                 GN_FIELD_BOUNDED_DECIMAL, 8, 0.001, 1.0},
                {"Ripetizioni", "Numero di somme: 1 .. 999",
                 GN_FIELD_BOUNDED_NATURAL, 3, 1, 999}
            }
        };

        std::ostringstream out;
        out << params.increment;

        std::string values[2] = {
            out.str(),
            std::to_string(params.repetitions)
        };

        if (!f1_pair_form::run(cfg, values)) return false;
        params.increment = std::stod(values[0]);
        params.repetitions = std::stoi(values[1]);
        return true;
    }
}

namespace f2_deriv_form
{
    void mask(const GnFormContext& context, void*)
    {
        const auto& layout = context.layout;
        const int width = std::max(1, layout.terminal_columns - 1);

        gn_screen_clear();
        gn_screen_cursor_visible(0);

        fcn_form::write(
            layout.header_top, 1,
            " Derivata discreta - differenze finite ",
            width, GN_SCREEN_TITLE);

        fcn_form::write(
            layout.header_top + 1, 3,
            "Confronto fra derivazione matriciale, iterativa e analitica",
            width - 3);

        fcn_form::separator(
            layout.top_separator_row, layout.terminal_columns);

        fcn_form::write(
            layout.viewport.top, 3,
            "Funzione: arctan(t). Intervallo simmetrico [-s, s].",
            width - 3);

        fcn_form::separator(
            layout.bottom_separator_row, layout.terminal_columns);

        fcn_form::separator(
            layout.status_separator_row, layout.terminal_columns);
    }

    bool prepare(GnFormContext& context, void*)
    {
        if (!context.fields || !context.values ||
            context.field_count != F2_DERIV_FIELD_COUNT)
            return false;

        const int col = std::min(
            45, std::max(35, context.layout.terminal_columns - 11));
        
        const int right_col = col + 6 - 1;
        
        const int row = context.layout.viewport.top + 4;

        context.fields[0] = GnEntrySpec{
            row, right_col - 3 + 1, //campo n lunghezza 3
            GN_FIELD_BOUNDED_NATURAL,
            3, 2.0, 500.0, 1,
            context.layout.echo_row
        };

        context.fields[1] = GnEntrySpec{
            row + 2, right_col - 6 +1, //campo span lunghezza 6
            GN_FIELD_BOUNDED_DECIMAL,
            6, 1.0, 10.0, 1,
            context.layout.echo_row
        };

        return true;
    }

    void render(const GnFormContext& context, void* user_data)
    {
        if (!context.fields || !context.values ||
            context.field_count != F2_DERIV_FIELD_COUNT ||
            context.lab >= context.field_count)
            return;

        mask(context, user_data);

        static const char* labels[] = {
            "Numero di nodi n",
            "Semiampiezza s"
        };

        static const char* hints[] = {
            "n: numero di punti di campionamento [2..500]",
            "s: intervallo di campionamento [-s,s], s in [1..10]"
        };

        for (std::size_t i = 0; i < context.field_count; ++i) {
            const auto& field = context.fields[i];

            fcn_form::write(
                field.row, 5,
                std::string(i == context.lab ? "> " : "  ") + labels[i],
                field.column - 6);

            fcn_form::write(
                field.row, field.column,
                fcn_form::field_value(
                    context.values[i], field.length),
                static_cast<int>(field.length),
                GN_SCREEN_FIELD);
        }

        gn_screen_clear_line(context.layout.echo_row);

        const int width =
            std::max(1, context.layout.terminal_columns - 1);

        fcn_form::write(
            context.layout.hint_row, 2,
            hints[context.lab],
            width - 2, GN_SCREEN_MESSAGE);

        fcn_form::write(
            context.layout.status_top, 2,
            "ESC Menu        F1 Help        F10 Esegui",
            width - 2, GN_SCREEN_STATUS);

        if (!context.message.empty()) {
            fcn_form::write(
                context.layout.echo_row, 2,
                context.message,
                width - 2, GN_SCREEN_ERROR);
        }

        gn_screen_flush();
    }

    GnFormChangeResult change(
        GnEntryCommand command,
        GnFormContext& context,
        void*)
    {
        return fcn_form::change_linear(command, context);
    }

    void help(const GnFormContext& context, void*)
    {
        const std::vector<std::string> lines = {
            "F1 HELP - Derivazione numerica",
            "",
            "Si campiona u(t) = arctan(t) su n nodi equidistanti.",
            "",
            "Parametri:",
            "  n: numero di nodi [2..500]",
            "  s: semiampiezza del dominio [1..10]",
            "",
            "Intervallo: [-s, s]",
            "Passo: h = 2s / (n-1)",
            "",
            "Vengono confrontate:",
            "  - derivazione mediante matrice D",
            "  - derivazione mediante iterazione",
            "  - derivata analitica 1/(1+t^2)",
            "",
            "F10 esegue il calcolo.",
            "ESC ritorna al menu.",
            "",
            "F1, ENTER oppure ESC: ritorno ai parametri"
        };

        gn_screen_clear();
        gn_screen_cursor_visible(0);

        const int width =
            std::max(1, context.layout.terminal_columns - 1);

        int row = 1;
        for (const auto& line : lines) {
            if (row > context.layout.terminal_rows)
                break;

            fcn_form::write(
                row, line.empty() ? 1 : 2,
                line, line.empty() ? width : width - 2,
                row == 1 ? GN_SCREEN_TITLE : GN_SCREEN_NORMAL);
            ++row;
        }

        gn_screen_flush();

        for (;;) {
            GnKeyEvent event{};
            const GnPollResult result = gn_pump_once(&event);

            if (result == GN_POLL_EMPTY) {
                gn_cooperative_pause();
                continue;
            }

            if (result == GN_POLL_ERROR ||
                event.code == GN_KEY_F1 ||
                event.code == GN_KEY_ENTER ||
                event.code == GN_KEY_ESCAPE)
                return;

            gn_screen_beep();
        }
    }

    bool prompt(F2DerivParams& params)
    {
        std::ostringstream span;
        span << params.domain_span;

        std::string values[F2_DERIV_FIELD_COUNT] = {
            std::to_string(params.n),
            span.str()
        };

        GnFormRunSpec spec;

        spec.layout_options.header_rows = 2;
        spec.layout_options.top_separator = true;
        spec.layout_options.bottom_separator = true;
        spec.layout_options.hint_line = true;
        spec.layout_options.echo_line = true;
        spec.layout_options.status_rows = 1;
        spec.layout_options.min_viewport_rows = 10;
        spec.layout_options.min_viewport_columns = 72;

        spec.values = values;
        spec.field_count = F2_DERIV_FIELD_COUNT;
        spec.prepare = prepare;
        spec.render = render;
        spec.change = change;
        spec.help = help;

        const GnFormRunResult result = gn_form_run_session(spec);

        if (result == GN_FORM_RUN_ACCEPT) {
            params.n = std::stoi(values[0]);
            params.domain_span = std::stod(values[1]);
            return true;
        }

        if (result == GN_FORM_RUN_ERROR)
            std::cerr << "Impossibile aprire il form Derivate.\n";

        return false;
    }

} // f2_deriv_form

namespace f2_multi_form {

    constexpr std::size_t MAX_FIELDS = 5;

    struct Field {
        const char* label;
        const char* hint;
        GnFieldType type;
        std::size_t length;
        double lower;
        double upper;
    };

    struct Config {
        const char* title;
        const char* subtitle;
        const char* description;
        const char* explanation;
        std::size_t count;
        Field fields[MAX_FIELDS];
        std::size_t interval_start;  // indice campo t0/a
        std::size_t interval_end;    // indice campo T/b
        bool sigma_bounded_by_n = false; // solo deconvoluzione
    };

    std::string decimal(double value) {
        std::ostringstream out;
        out << std::setprecision(10) << value;
        return out.str();
    }

    void mask(const GnFormContext& ctx, void* data) {
        const auto& cfg = *static_cast<const Config*>(data);
        const auto& l = ctx.layout;
        const int width = std::max(1, l.terminal_columns - 1);
        gn_screen_clear();
        gn_screen_cursor_visible(0);
        fcn_form::write(l.header_top, 1, cfg.title,
                        width, GN_SCREEN_TITLE);
        fcn_form::write(l.header_top + 1, 3, cfg.subtitle,
                        width - 3);
        fcn_form::separator(l.top_separator_row, l.terminal_columns);
        fcn_form::write(l.viewport.top, 3, cfg.description,
                        width - 3);
        fcn_form::separator(l.bottom_separator_row, l.terminal_columns);
        fcn_form::separator(l.status_separator_row, l.terminal_columns);
    }

    bool prepare(GnFormContext& ctx, void* data) {
        if (!data || !ctx.fields || !ctx.values) return false;
        const auto& cfg = *static_cast<const Config*>(data);
        if (ctx.field_count != cfg.count || cfg.count > MAX_FIELDS ||
            cfg.count < 1) return false;

        const int first_col = std::min(
            59, std::max(45, ctx.layout.terminal_columns - 23));
        const int first_row = ctx.layout.viewport.top + 3;
        std::size_t max_length = 0;
        for (std::size_t i = 0; i < cfg.count; ++i) {
            const auto& f = cfg.fields[i];
            ctx.fields[i] = GnEntrySpec{
                first_row + static_cast<int>(2 * i),
                first_col, f.type, f.length, f.lower, f.upper,
                1, ctx.layout.echo_row
            };
            max_length = std::max(max_length, f.length);
        }
        const int right_col = first_col + static_cast<int>(max_length) - 1;
        for (std::size_t i = 0; i < cfg.count; ++i) {
            ctx.fields[i].column = right_col -
                static_cast<int>(ctx.fields[i].length) + 1;
        }
        return true;
    }

    void render(const GnFormContext& ctx, void* data) {
        if (!data || !ctx.fields || !ctx.values ||
            ctx.lab >= ctx.field_count) return;
        const auto& cfg = *static_cast<const Config*>(data);
        if (ctx.field_count != cfg.count) return;
        mask(ctx, data);
        for (std::size_t i = 0; i < cfg.count; ++i) {
            const auto& f = ctx.fields[i];
            fcn_form::write(f.row, 5,
                std::string(i == ctx.lab ? "> " : "  ") +
                    cfg.fields[i].label,
                f.column - 6);
            fcn_form::write(f.row, f.column,
                fcn_form::field_value(ctx.values[i], f.length),
                static_cast<int>(f.length), GN_SCREEN_FIELD);
        }
        gn_screen_clear_line(ctx.layout.echo_row);
        const int width = std::max(1, ctx.layout.terminal_columns - 1);
        fcn_form::write(ctx.layout.hint_row, 2,
            cfg.fields[ctx.lab].hint, width - 2, GN_SCREEN_MESSAGE);
        fcn_form::write(ctx.layout.status_top, 2,
            "ESC Menu     F1 Help     F10 Esegui",
            width - 2, GN_SCREEN_STATUS);
        if (!ctx.message.empty()) {
            fcn_form::write(ctx.layout.echo_row, 2,
                ctx.message, width - 2, GN_SCREEN_ERROR);
        }
        gn_screen_flush();
    }

    GnFormChangeResult change(GnEntryCommand command,
                              GnFormContext& ctx, void*) {
        return fcn_form::change_linear(command, ctx);
    }

    void help(const GnFormContext& ctx, void* data) {
        const auto& cfg = *static_cast<const Config*>(data);
        const int width = std::max(1, ctx.layout.terminal_columns - 1);
        std::vector<std::string> lines = {
            std::string("F1 HELP - ") + cfg.title,
            "", cfg.explanation, "", "Parametri:"
        };
        for (std::size_t i = 0; i < cfg.count; ++i) {
            lines.push_back(
                std::string("  ") + cfg.fields[i].hint);
        }
        lines.push_back("");
        lines.push_back("F10 esegue. ESC torna al menu.");
        lines.push_back("F1 / ENTER / ESC: ritorno al form");
        gn_screen_clear();
        gn_screen_cursor_visible(0);
        int row = 1;
        for (const auto& line : lines) {
            if (row > ctx.layout.terminal_rows) break;
            fcn_form::write(row, 2, line, width - 2,
                row == 1 ? GN_SCREEN_TITLE : GN_SCREEN_NORMAL);
            ++row;
        }
        gn_screen_flush();
        for (;;) {
            GnKeyEvent event{};
            const GnPollResult result = gn_pump_once(&event);
            if (result == GN_POLL_EMPTY) {
                gn_cooperative_pause();
                continue;
            }
            if (result == GN_POLL_ERROR ||
                event.code == GN_KEY_F1 ||
                event.code == GN_KEY_ENTER ||
                event.code == GN_KEY_ESCAPE) return;
            gn_screen_beep();
        }
    }

    bool validate(GnFormContext& ctx, void* data) {
        const auto& cfg = *static_cast<const Config*>(data);
        for (std::size_t i = 0; i < cfg.count; ++i) {
            if (ctx.values[i].empty()) {
                ctx.lab = i;
                ctx.message = "Il campo non puo' essere vuoto";
                return false;
            }
        }
        // Dopo la validazione individuale GNPORT, controlla la relazione.
        const double left = std::stod(ctx.values[cfg.interval_start]);
        const double right = std::stod(ctx.values[cfg.interval_end]);
        if (!(right > left)) {
            ctx.lab = cfg.interval_end;
            ctx.message = "Estremo finale deve essere > iniziale";
            return false;
        }
        if (cfg.sigma_bounded_by_n) {
            const int n = std::stoi(ctx.values[2]);
            const double sigma = std::stod(ctx.values[3]);
            if (sigma > n - 1) {
                ctx.lab = 3;
                ctx.message = "sigma deve essere <= N-1";
                return false;
            }
        }
        return true;
    }

    bool run(Config& cfg, std::string* values) {
        GnFormRunSpec spec{};
        spec.layout_options.header_rows = 2;
        spec.layout_options.top_separator = true;
        spec.layout_options.bottom_separator = true;
        spec.layout_options.hint_line = true;
        spec.layout_options.echo_line = true;
        spec.layout_options.status_rows = 1;
        spec.layout_options.min_viewport_rows = 14;
        spec.layout_options.min_viewport_columns = 80;
        spec.values = values;
        spec.field_count = cfg.count;
        spec.user_data = &cfg;
        spec.prepare = prepare;
        spec.render = render;
        spec.change = change;
        spec.help = help;
        spec.validate = validate;
        const auto result = gn_form_run_session(spec);
        if (result == GN_FORM_RUN_ERROR)
            std::cerr << "Errore nella sessione form Foglio 2.\n";
        return result == GN_FORM_RUN_ACCEPT;
    }
}

namespace f2_cauchy_form {
    bool prompt(F2CauchyParams& p) {
        static f2_multi_form::Config cfg{
            " Cauchy - problema ai valori iniziali ",
            "Risoluzione discreta per tre termini forzanti",
            "Griglia temporale [t0,T], condizione x(t0) = x0",
            "Prove per f(t)=t, sin(t), cos(t); schema in avanti.",
            4,
            {
                {"Numero nodi n", "n: 2 .. 400", GN_FIELD_BOUNDED_NATURAL, 3, 2, 400},
                {"Tempo iniziale t0", "t0: -100 .. 100", GN_FIELD_BOUNDED_DECIMAL, 12, -100, 100},
                {"Tempo finale T", "T: -100 .. 100, T > t0", GN_FIELD_BOUNDED_DECIMAL, 12, -100, 100},
                {"Condizione iniziale x0", "x0: -100 .. 100", GN_FIELD_BOUNDED_DECIMAL, 12, -100, 100}
            },
            1, 2
        };
        std::string v[] = {std::to_string(p.n),
            f2_multi_form::decimal(p.t0), f2_multi_form::decimal(p.T),
            f2_multi_form::decimal(p.x0)};
        if (!f2_multi_form::run(cfg, v)) return false;
        p.n = std::stoi(v[0]); p.t0 = std::stod(v[1]);
        p.T = std::stod(v[2]); p.x0 = std::stod(v[3]);
        return true;
    }
}

namespace f2_bordo_form {
    bool prompt(F2BordoParams& p) {
        static f2_multi_form::Config cfg{
            " Problema differenziale ai limiti ",
            "Risoluzione per fattorizzazione LU",
            "Griglia [t0,T] con valori imposti x(t0), x(T)",
            "BVP con 2 condizioni ai limiti; forzante cos(t).",
            5,
            {
                {"Numero nodi n", "n: 3 .. 300", GN_FIELD_BOUNDED_NATURAL, 3, 3, 300},
                {"Tempo iniziale t0", "t0: -100 .. 100", GN_FIELD_BOUNDED_DECIMAL, 12, -100, 100},
                {"Tempo finale T", "T: -100 .. 100, T > t0", GN_FIELD_BOUNDED_DECIMAL, 12, -100, 100},
                {"Valore al bordo x0", "x0: -100 .. 100", GN_FIELD_BOUNDED_DECIMAL, 12, -100, 100},
                {"Valore al bordo x1", "x1: -100 .. 100", GN_FIELD_BOUNDED_DECIMAL, 12, -100, 100}
            },
            1, 2
        };
        std::string v[] = {std::to_string(p.n), f2_multi_form::decimal(p.t0),
            f2_multi_form::decimal(p.T), f2_multi_form::decimal(p.x0),
            f2_multi_form::decimal(p.x1)};
        if (!f2_multi_form::run(cfg, v)) return false;
        p.n = std::stoi(v[0]); p.t0 = std::stod(v[1]);
        p.T = std::stod(v[2]); p.x0 = std::stod(v[3]);
        p.x1 = std::stod(v[4]);
        return true;
    }
}

namespace f2_integral_form {
    bool prompt(F2IntegralParams& p) {
        static f2_multi_form::Config cfg{
            " Integrazione numerica discreta ",
            "Integrazione, derivazione, norme e condizionamento",
            "Intervallo di integrazione [a,b] e N nodi",
            "Integranda 1/(1+x^2), confronto con arctan(x).",
            3,
            {
                {"Estremo a", "a: -100 .. 100", GN_FIELD_BOUNDED_DECIMAL, 12, -100, 100},
                {"Estremo b", "b: -100 .. 100, b > a", GN_FIELD_BOUNDED_DECIMAL, 12, -100, 100},
                {"Numero nodi N", "N: 3 .. 200", GN_FIELD_BOUNDED_NATURAL, 3, 3, 200}
            },
            0, 1
        };
        std::string v[] = {f2_multi_form::decimal(p.a),
            f2_multi_form::decimal(p.b), std::to_string(p.N)};
        if (!f2_multi_form::run(cfg, v)) return false;
        p.a = std::stod(v[0]); p.b = std::stod(v[1]);
        p.N = std::stoi(v[2]);
        return true;
    }
}

namespace f2_deconv_form {
    bool prompt(F2DeconvParams& p) {
        static f2_multi_form::Config cfg{
            " Deconvoluzione - kernel di Gauss ",
            "Confronto di convoluzioni e condizionamento",
            "Intervallo, griglia, ampiezza sigma*h e normalizzazione",
            "Sigma moltiplica il passo h; 1 <= sigma <= N-1; normalizzazione 0/1.",
            5,
            {
                {"Estremo a", "a: -100 .. 100", GN_FIELD_BOUNDED_DECIMAL, 12, -100, 100},
                {"Estremo b", "b: -100 .. 100, b > a", GN_FIELD_BOUNDED_DECIMAL, 12, -100, 100},
                {"Numero nodi N", "N: 10 .. 120 (LU e matrici dense)", GN_FIELD_BOUNDED_NATURAL, 3, 10, 120},
                {"Sigma (in passi h)", "sigma: 1 .. N-1", GN_FIELD_BOUNDED_DECIMAL, 8, 1, 119},
                {"Kernel normalizzato", "KG_Normal: 1=si, 0=no", GN_FIELD_BOUNDED_NATURAL, 1, 0, 1}
            },
            0, 1, true
        };
        std::string v[] = {f2_multi_form::decimal(p.a),
            f2_multi_form::decimal(p.b), std::to_string(p.N),
            f2_multi_form::decimal(p.sigma), p.KG_Normal ? "1" : "0"};
        if (!f2_multi_form::run(cfg, v)) return false;
        p.a = std::stod(v[0]); p.b = std::stod(v[1]);
        p.N = std::stoi(v[2]); p.sigma = std::stod(v[3]);
        p.KG_Normal = std::stoi(v[4]) != 0;
        return true;
    }
}

namespace f2_norme_form
{
    using fcn_form::write;
    using fcn_form::separator;
    using fcn_form::field_value;
    using fcn_form::change_linear;


    void f2_norme_mask(const GnFormContext& context)
    {
        const GnFormLayout& layout = context.layout;
        const int width = std::max(1, layout.terminal_columns - 1);
        const int field_column =
            std::min(45, std::max(35, width - 10));
        const int first_field_row = layout.viewport.top + 5;

        gn_screen_clear();
        gn_screen_cursor_visible(0);

        write(
            layout.header_top,
            1,
            " Norme matriciali - confronto numerico ",
            width,
            GN_SCREEN_TITLE);

        write(
            layout.header_top + 1,
            3,
            "Confronto fra norme e numeri di condizionamento",
            width - 3);

        separator(
            layout.top_separator_row,
            layout.terminal_columns);

        int row = layout.viewport.top;

        write(
            row++,
            3,
            "Confronta diverse norme della matrice triangolare di test",
            width - 3);

        write(
            row++,
            3,
            "al crescere della dimensione N.",
            width - 3);

        write(
            row++,
            3,
            "Le dimensioni usate sono 10, 20, 40, ... fino a N max.",
            width - 3);

        write(
            first_field_row,
            5,
            "  Dimensione massima N",
            field_column - 6);

        write(
            first_field_row + 2,
            5,
            "  Ripetizioni timing",
            field_column - 6);

        separator(
            layout.bottom_separator_row,
            layout.terminal_columns);

        separator(
            layout.status_separator_row,
            layout.terminal_columns);
    }


    void f2_norme_show(const GnFormContext& context)
    {
        static const char* labels[F2_NORME_FIELD_COUNT] = {
            "Dimensione massima N",
            "Ripetizioni timing"
        };

        for (std::size_t i = 0; i < context.field_count; ++i) {

            write(
                context.fields[i].row,
                5,
                std::string(i == context.lab ? "> " : "  ") + labels[i],
                context.fields[i].column - 6);

            write(
                context.fields[i].row,
                context.fields[i].column,
                field_value(
                    context.values[i],
                    context.fields[i].length),
                static_cast<int>(context.fields[i].length),
                GN_SCREEN_FIELD);
        }

        gn_screen_clear_line(context.layout.echo_row);
    }


    void f2_norme_dispdid(const GnFormContext& context)
    {
        static const char* hints[F2_NORME_FIELD_COUNT] = {
            "N max: ultima dimensione della progressione 10,20,40,... [10..640]",
            "timing: numero di misure da mediare per ciascun metodo [1..20]"
        };

        const int width =
            std::max(1, context.layout.terminal_columns - 1);

        write(
            context.layout.hint_row,
            2,
            hints[context.lab],
            width - 2,
            GN_SCREEN_MESSAGE);
    }


    void f2_norme_keyvalid(const GnFormContext& context)
    {
        const int width =
            std::max(1, context.layout.terminal_columns - 1);

        write(
            context.layout.status_top,
            2,
            "ESC Menu        F1 Help        F10 Esegui",
            width - 2,
            GN_SCREEN_STATUS);
    }


    void f2_norme_message(const GnFormContext& context)
    {
        if (context.message.empty()) return;

        const int width =
            std::max(1, context.layout.terminal_columns - 1);

        write(
            context.layout.echo_row,
            2,
            context.message,
            width - 2,
            GN_SCREEN_ERROR);
    }


    bool f2_norme_prepare(
        GnFormContext& context,
        void*)
    {
        if (context.fields == nullptr ||
            context.values == nullptr ||
            context.field_count != F2_NORME_FIELD_COUNT)
        {
            return false;
        }

        const int field_column =
            std::min(
                45,
                std::max(
                    35,
                    context.layout.terminal_columns - 11));

        const int first_field_row =
            context.layout.viewport.top + 5;


        context.fields[0] = GnEntrySpec{
            first_field_row,
            field_column,
            GN_FIELD_BOUNDED_NATURAL,
            3,
            10.0,
            640.0,
            1,
            context.layout.echo_row
        };


        context.fields[1] = GnEntrySpec{
            first_field_row + 2,
            field_column,
            GN_FIELD_BOUNDED_NATURAL,
            2,
            1.0,
            20.0,
            1,
            context.layout.echo_row
        };


        return true;
    }


    void f2_norme_render(
        const GnFormContext& context,
        void*)
    {
        if (context.fields == nullptr ||
            context.values == nullptr ||
            context.field_count != F2_NORME_FIELD_COUNT ||
            context.lab >= context.field_count)
        {
            return;
        }

        f2_norme_mask(context);
        f2_norme_show(context);
        f2_norme_dispdid(context);
        f2_norme_keyvalid(context);
        f2_norme_message(context);

        gn_screen_flush();
    }


    GnFormChangeResult f2_norme_change(
        GnEntryCommand command,
        GnFormContext& context,
        void*)
    {
        // Due campi lineari: adotta la policy condivisa FCN.
        return change_linear(command, context);
    }


    void f2_norme_help(
        const GnFormContext& context,
        void*)
    {
        const int width =
            std::max(1, context.layout.terminal_columns - 1);

        const std::vector<std::string> lines = {

            "F1 HELP - Norme matriciali e condizionamento",
            "",
            "Norme disponibili in matrix_calcola_norma:",
            "  1   norma 1 indotta: massima somma assoluta per colonna",
            "  0   norma infinito indotta: massima somma assoluta per riga",
            " -1   norma di Frobenius: radice della somma dei quadrati",
            "",
            "Norma 2 spettrale, quattro implementazioni sperimentate:",
            "  2 (1R)   A^T A implicita; Rayleigh calcolato solo alla fine",
            " 12 (AllR) A^T A implicita; Rayleigh ad ogni iterazione",
            " 22 (AtA)  costruisce esplicitamente A^T A, poi usa le potenze",
            "  3        tentativo storico mediante fattorizzazione LU di A^T A",
            "",
            "Costo computazionale:",
            "  1R evita il ricalcolo di A^T(Aq) per il quoziente di Rayleigh;",
            "  AllR paga quindi due prodotti matrice-vettore aggiuntivi per iterazione.",
            "  AtA evita questi prodotti iterativi ma costruisce A^T A: costo O(n^3).",
            "",
            "I codici 2, 12, 22 e 3 cercano tutti la stessa norma spettrale.",
            "La variante LU e' una bozza sperimentale, non un metodo affidabile.",
            "",
            "Parametri:",
            "  N max   progressione 10, 20, 40, ... fino al limite indicato",
            "  timing  ripetizioni usate per stabilizzare le misure dei tempi",
            "",
            "F10 esegue il confronto; ESC torna al menu.",
            "F1, ENTER oppure ESC: ritorno ai parametri"
        };


        gn_screen_clear();
        gn_screen_cursor_visible(0);

        int row = 1;

        for (const std::string& line : lines) {

            if (row > context.layout.terminal_rows)
                break;

            write(
                row,
                line.empty() ? 1 : 2,
                line,
                line.empty() ? width : width - 2,
                row == 1
                    ? GN_SCREEN_TITLE
                    : GN_SCREEN_NORMAL);

            ++row;
        }

        gn_screen_flush();


        for (;;) {

            GnKeyEvent event{};

            const GnPollResult result =
                gn_pump_once(&event);

            if (result == GN_POLL_EMPTY) {
                gn_cooperative_pause();
                continue;
            }

            if (result == GN_POLL_ERROR)
                return;

            if (event.code == GN_KEY_F1 ||
                event.code == GN_KEY_ENTER ||
                event.code == GN_KEY_ESCAPE)
            {
                return;
            }

            gn_screen_beep();
        }
    }


    bool prompt(F2NormeParams& params)
    {
        std::string values[F2_NORME_FIELD_COUNT] = {
            std::to_string(params.n_max),
            std::to_string(params.timing_reps)
        };


        GnFormRunSpec spec;

        spec.layout_options.header_rows = 2;
        spec.layout_options.top_separator = true;
        spec.layout_options.bottom_separator = true;
        spec.layout_options.hint_line = true;
        spec.layout_options.echo_line = true;
        spec.layout_options.status_rows = 1;

        spec.layout_options.min_viewport_rows = 10;
        spec.layout_options.min_viewport_columns = 72;

        spec.values = values;
        spec.field_count = F2_NORME_FIELD_COUNT;

        spec.prepare = f2_norme_prepare;
        spec.render = f2_norme_render;
        spec.change = f2_norme_change;
        spec.help = f2_norme_help;


        const GnFormRunResult result =
            gn_form_run_session(spec);


        if (result == GN_FORM_RUN_ACCEPT) {

            // Tipo e bounds sono gia' validati da ENTRY.
            params.n_max =
                std::stoi(values[0]);

            params.timing_reps =
                std::stoi(values[1]);

            return true;
        }


        if (result == GN_FORM_RUN_ERROR) {
            std::cerr
                << "Impossibile aprire il form Norme.\n";
        }


        return false;
    }

} // namespace f2_norme_form

namespace f3_svd_test_form
{
        using fcn_form::write;
        using fcn_form::separator;
        using fcn_form::field_value;
        using fcn_form::change_linear;

    void f3_svd_test_mask(const GnFormContext& context)
    {

        const GnFormLayout& layout = context.layout;
        const int width = std::max(1, layout.terminal_columns - 1);
        const int field_column = std::min(39, std::max(31, width - 10));
        const int first_field_row = layout.viewport.top + 6;

        gn_screen_clear();
        gn_screen_cursor_visible(0);

        fcn_form::write(
            layout.header_top,
            1,
            " SVD - collaudo della bidiagonalizzazione ",
            width,
            GN_SCREEN_TITLE);

        fcn_form::write(
            layout.header_top + 1,
            3,
            "Parametri della matrice casuale usata dal test",
            width - 3);

        fcn_form::separator(layout.top_separator_row, layout.terminal_columns);

        int row = layout.viewport.top;
        fcn_form::write(row++, 3,
            "Il test costruisce una matrice casuale X di dimensione n x d.",
            width - 3);
        fcn_form::write(row++, 3,
            "La riduce a forma bidiagonale e verifica ortogonalita',",
            width - 3);
        fcn_form::write(row++, 3,
            "ricostruzione di X e norme del residuo numerico.",
            width - 3);
        ++row;
        fcn_form::write(row++, 3,
            "Righe e colonne sono indipendenti: la matrice puo' essere",
            width - 3);
        fcn_form::write(row++, 3,
            "alta, quadrata oppure larga.",
            width - 3);

        fcn_form::write(first_field_row, 5, "  Numero di righe n", field_column - 6);
        fcn_form::write(first_field_row + 2, 5, "  Numero di colonne d", field_column - 6);

        fcn_form::separator(layout.bottom_separator_row, layout.terminal_columns);
        fcn_form::separator(layout.status_separator_row, layout.terminal_columns);
    }

    void f3_svd_test_show(const GnFormContext& context)
    {
        static const char* labels[F3_SVD_TEST_FIELD_COUNT] = {
            "Numero di righe n",
            "Numero di colonne d"
        };

        for (std::size_t i = 0; i < context.field_count; ++i) {
            fcn_form::write(
                context.fields[i].row,
                5,
                std::string(i == context.lab ? "> " : "  ") + labels[i],
                context.fields[i].column - 6);

            fcn_form::write(
                context.fields[i].row,
                context.fields[i].column,
                fcn_form::field_value(context.values[i], context.fields[i].length),
                static_cast<int>(context.fields[i].length),
                GN_SCREEN_FIELD);
        }

        gn_screen_clear_line(context.layout.echo_row);
    }

    void f3_svd_test_dispdid(const GnFormContext& context)
    {
        static const char* hints[F3_SVD_TEST_FIELD_COUNT] = {
            "n: numero di righe, naturale [1..9999]",
            "d: numero di colonne, naturale [1..9999]"
        };

        const int width = std::max(1, context.layout.terminal_columns - 1);
        fcn_form::write(
            context.layout.hint_row,
            2,
            hints[context.lab],
            width - 2,
            GN_SCREEN_MESSAGE);
    }

    void f3_svd_test_keyvalid(const GnFormContext& context)
    {
        const int width = std::max(1, context.layout.terminal_columns - 1);

        fcn_form::write(
            context.layout.status_top,
            2,
            "ESC Menu        F1 Help        F10 Start",
            width - 2,
            GN_SCREEN_STATUS);
    }

    void f3_svd_test_message(const GnFormContext& context)
    {
        if (context.message.empty()) return;

        const int width = std::max(1, context.layout.terminal_columns - 1);
        fcn_form::write(
            context.layout.echo_row,
            2,
            context.message,
            width - 2,
            GN_SCREEN_ERROR);
    }

    bool f3_svd_test_prepare(GnFormContext& context, void*)
    {
        if (context.fields == nullptr ||
            context.values == nullptr ||
            context.field_count != F3_SVD_TEST_FIELD_COUNT)
        {
            return false;
        }

        const int field_column =
            std::min(39, std::max(31, context.layout.terminal_columns - 11));
        const int first_field_row = context.layout.viewport.top + 6;

        context.fields[0] = GnEntrySpec{
            first_field_row,
            field_column,
            GN_FIELD_BOUNDED_NATURAL,
            4,
            1.0,
            9999.0,
            1,
            context.layout.echo_row
        };

        context.fields[1] = GnEntrySpec{
            first_field_row + 2,
            field_column,
            GN_FIELD_BOUNDED_NATURAL,
            4,
            1.0,
            9999.0,
            1,
            context.layout.echo_row
        };

        return true;
    }

    void f3_svd_test_render(const GnFormContext& context, void*)
    {
        if (context.fields == nullptr ||
            context.values == nullptr ||
            context.field_count != F3_SVD_TEST_FIELD_COUNT ||
            context.lab >= context.field_count)
        {
            return;
        }

        f3_svd_test_mask(context);
        f3_svd_test_show(context);
        f3_svd_test_dispdid(context);
        f3_svd_test_keyvalid(context);
        f3_svd_test_message(context);

        gn_screen_flush();
    }


    /* CHANGE specifica del form: per ora sceglie la policy lineare FCN. */
    GnFormChangeResult f3_svd_test_change(
        GnEntryCommand command,
        GnFormContext& context,
        void*)
    {
        return fcn_form::change_linear(command, context);
    }

    void f3_svd_test_help(const GnFormContext& context, void*)
    {
        const int width = std::max(1, context.layout.terminal_columns - 1);
        const std::vector<std::string> lines = {
            "F1 HELP - SVD / test di bidiagonalizzazione",
            "",
            "Obiettivo",
            "  Verificare la riduzione X = U0 B V0^T ottenuta con",
            "  trasformazioni di Householder e Golub-Kahan.",
            "",
            "Parametri",
            "  n  numero di righe della matrice casuale X",
            "  d  numero di colonne della matrice casuale X",
            "",
            "Uso del form SVD",
            "  ENTER/TAB e i cursori previsti dalla rotta cambiano campo.",
            "  SPACE modifica il valore; digitazione diretta lo sostituisce.",
            "",
            "Cosa osservare nel rapporto",
            "  - B deve risultare bidiagonale;",
            "  - U0 e V0 devono essere ortogonali;",
            "  - il residuo X - U0 B V0^T deve essere prossimo a zero;",
            "  - le diverse stime della norma spettrale devono concordare.",
            "",
            "Dopo F10 il rapporto usa lo stdio normale: la scrollbar del",
            "terminale consente di rileggere anche l'output oltre lo schermo.",
            "",
            "F1, ENTER oppure ESC: ritorno ai parametri"
        };

        gn_screen_clear();
        gn_screen_cursor_visible(0);

        int row = 1;
        for (const std::string& line : lines) {
            if (row > context.layout.terminal_rows) break;
            fcn_form::write(
                row,
                line.empty() ? 1 : 2,
                line,
                line.empty() ? width : width - 2,
                row == 1 ? GN_SCREEN_TITLE : GN_SCREEN_NORMAL);
            ++row;
        }
        gn_screen_flush();

        for (;;) {
            GnKeyEvent event{};
            const GnPollResult result = gn_pump_once(&event);

            if (result == GN_POLL_EMPTY) {
                gn_cooperative_pause();
                continue;
            }
            if (result == GN_POLL_ERROR) return;

            if (event.code == GN_KEY_F1 ||
                event.code == GN_KEY_ENTER ||
                event.code == GN_KEY_ESCAPE)
            {
                return;
            }

            gn_screen_beep();
        }
    }

    bool prompt(int& n, int& d)
    {
        std::string values[F3_SVD_TEST_FIELD_COUNT] = {
            std::to_string(n),
            std::to_string(d)
        };

        GnFormRunSpec spec;
        spec.layout_options.header_rows = 2;
        spec.layout_options.top_separator = true;
        spec.layout_options.bottom_separator = true;
        spec.layout_options.hint_line = true;
        spec.layout_options.echo_line = true;
        spec.layout_options.status_rows = 1;
        spec.layout_options.min_viewport_rows = 10;
        spec.layout_options.min_viewport_columns = 68;

        spec.values = values;
        spec.field_count = F3_SVD_TEST_FIELD_COUNT;
        spec.prepare = f3_svd_test_prepare;
        spec.render = f3_svd_test_render;
        spec.change = f3_svd_test_change;
        spec.help = f3_svd_test_help;

        const GnFormRunResult result = gn_form_run_session(spec);

        if (result == GN_FORM_RUN_ACCEPT) {
            // Tipo e bounds sono gia' stati validati da ENTRY nel runner.
            n = std::stoi(values[0]);
            d = std::stoi(values[1]);
            return true;
        }

        if (result == GN_FORM_RUN_ERROR) {
            // L'errore infrastrutturale viene assorbito dal layer prompt:
            // fcn_all.cpp deve decidere solo se eseguire o no l'action.
            std::cerr << "Impossibile aprire il form SVD.\n";
        }

        return false;
    }

} // namespace f3_svd_test_form

namespace f3_svd_form
{
    using fcn_form::write;
    using fcn_form::separator;
    using fcn_form::change_linear;

    void f3_svd_mask(const GnFormContext& context)
    {
        const GnFormLayout& layout = context.layout;
        const int width = std::max(1, layout.terminal_columns - 1);
        const int field_column = std::min(39, std::max(31, width - 10));
        const int first_field_row = layout.viewport.top + 6;

        gn_screen_clear();
        gn_screen_cursor_visible(0);

        fcn_form::write(
            layout.header_top,
            1,
            " SVD - decomposizione completa ",
            width,
            GN_SCREEN_TITLE);

        fcn_form::write(
            layout.header_top + 1,
            3,
            "Parametri della matrice casuale da decomporre",
            width - 3);

        fcn_form::separator(layout.top_separator_row, layout.terminal_columns);

        int row = layout.viewport.top;
        fcn_form::write(row++, 3,
            "Costruisce una matrice casuale X di dimensione n x d,",
            width - 3);
        fcn_form::write(row++, 3,
            "la bidiagonalizza e calcola la SVD completa.",
            width - 3);
        fcn_form::write(row++, 3,
            "Il rapporto confronta ricostruzione, ortogonalita' e",
            width - 3);
        fcn_form::write(row++, 3,
            "valori singolari con gli autovalori di X^T X.",
            width - 3);

        fcn_form::write(first_field_row, 5, "  Numero di righe n", field_column - 6);
        fcn_form::write(first_field_row + 2, 5, "  Numero di colonne d", field_column - 6);

        fcn_form::separator(layout.bottom_separator_row, layout.terminal_columns);
        fcn_form::separator(layout.status_separator_row, layout.terminal_columns);
    }

    void f3_svd_show(const GnFormContext& context)
    {
        static const char* labels[F3_SVD_FIELD_COUNT] = {
            "Numero di righe n",
            "Numero di colonne d"
        };

        for (std::size_t i = 0; i < context.field_count; ++i) {
            fcn_form::write(
                context.fields[i].row,
                5,
                std::string(i == context.lab ? "> " : "  ") + labels[i],
                context.fields[i].column - 6);

            fcn_form::write(
                context.fields[i].row,
                context.fields[i].column,
                fcn_form::field_value(context.values[i], context.fields[i].length),
                static_cast<int>(context.fields[i].length),
                GN_SCREEN_FIELD);
        }

        gn_screen_clear_line(context.layout.echo_row);
    }

    void f3_svd_dispdid(const GnFormContext& context)
    {
        static const char* hints[F3_SVD_FIELD_COUNT] = {
            "n: numero di righe, naturale [3..100]",
            "d: numero di colonne, naturale [3..100]"
        };

        const int width = std::max(1, context.layout.terminal_columns - 1);
        fcn_form::write(
            context.layout.hint_row,
            2,
            hints[context.lab],
            width - 2,
            GN_SCREEN_MESSAGE);
    }

    void f3_svd_keyvalid(const GnFormContext& context)
    {
        const int width = std::max(1, context.layout.terminal_columns - 1);

        fcn_form::write(
            context.layout.status_top,
            2,
            "ESC Menu        F1 Help        F10 Esegui",
            width - 2,
            GN_SCREEN_STATUS);
    }

    void f3_svd_message(const GnFormContext& context)
    {
        if (context.message.empty()) return;

        const int width = std::max(1, context.layout.terminal_columns - 1);
        fcn_form::write(
            context.layout.echo_row,
            2,
            context.message,
            width - 2,
            GN_SCREEN_ERROR);
    }

    bool f3_svd_prepare(GnFormContext& context, void*)
    {
        if (context.fields == nullptr ||
            context.values == nullptr ||
            context.field_count != F3_SVD_FIELD_COUNT)
        {
            return false;
        }

        const int field_column =
            std::min(39, std::max(31, context.layout.terminal_columns - 11));
        const int first_field_row = context.layout.viewport.top + 6;

        context.fields[0] = GnEntrySpec{
            first_field_row,
            field_column,
            GN_FIELD_BOUNDED_NATURAL,
            3,
            3.0,
            100.0,
            1,
            context.layout.echo_row
        };

        context.fields[1] = GnEntrySpec{
            first_field_row + 2,
            field_column,
            GN_FIELD_BOUNDED_NATURAL,
            3,
            3.0,
            100.0,
            1,
            context.layout.echo_row
        };

        return true;
    }

    void f3_svd_render(const GnFormContext& context, void*)
    {
        if (context.fields == nullptr ||
            context.values == nullptr ||
            context.field_count != F3_SVD_FIELD_COUNT ||
            context.lab >= context.field_count)
        {
            return;
        }

        f3_svd_mask(context);
        f3_svd_show(context);
        f3_svd_dispdid(context);
        f3_svd_keyvalid(context);
        f3_svd_message(context);

        gn_screen_flush();
    }

    GnFormChangeResult f3_svd_change(
        GnEntryCommand command,
        GnFormContext& context,
        void*)
    {
        return fcn_form::change_linear(command, context);
    }

    void f3_svd_help(const GnFormContext& context, void*)
    {
        const int width = std::max(1, context.layout.terminal_columns - 1);
        const std::vector<std::string> lines = {
            "F1 HELP - SVD completa",
            "",
            "Obiettivo",
            "  Calcolare la decomposizione ai valori singolari di una",
            "  matrice casuale X e verificare numericamente i fattori.",
            "",
            "Parametri",
            "  n  numero di righe della matrice casuale X [3..100]",
            "  d  numero di colonne della matrice casuale X [3..100]",
            "",
            "Uso del form",
            "  ENTER/TAB e i cursori previsti dalla rotta cambiano campo.",
            "  SPACE modifica il valore; digitazione diretta lo sostituisce.",
            "",
            "F10 esegue la decomposizione; ESC torna al menu.",
            "",
            "F1, ENTER oppure ESC: ritorno ai parametri"
        };

        gn_screen_clear();
        gn_screen_cursor_visible(0);

        int row = 1;
        for (const std::string& line : lines) {
            if (row > context.layout.terminal_rows) break;
            fcn_form::write(
                row,
                line.empty() ? 1 : 2,
                line,
                line.empty() ? width : width - 2,
                row == 1 ? GN_SCREEN_TITLE : GN_SCREEN_NORMAL);
            ++row;
        }
        gn_screen_flush();

        for (;;) {
            GnKeyEvent event{};
            const GnPollResult result = gn_pump_once(&event);

            if (result == GN_POLL_EMPTY) {
                gn_cooperative_pause();
                continue;
            }
            if (result == GN_POLL_ERROR) return;

            if (event.code == GN_KEY_F1 ||
                event.code == GN_KEY_ENTER ||
                event.code == GN_KEY_ESCAPE)
            {
                return;
            }

            gn_screen_beep();
        }
    }

        bool prompt(int& n, int& d)
    {
        std::string values[F3_SVD_FIELD_COUNT] = {
            std::to_string(n),
            std::to_string(d)
        };

        GnFormRunSpec spec;
        spec.layout_options.header_rows = 2;
        spec.layout_options.top_separator = true;
        spec.layout_options.bottom_separator = true;
        spec.layout_options.hint_line = true;
        spec.layout_options.echo_line = true;
        spec.layout_options.status_rows = 1;
        spec.layout_options.min_viewport_rows = 10;
        spec.layout_options.min_viewport_columns = 68;

        spec.values = values;
        spec.field_count = F3_SVD_FIELD_COUNT;
        spec.prepare = f3_svd_prepare;
        spec.render = f3_svd_render;
        spec.change = f3_svd_change;
        spec.help = f3_svd_help;

        const GnFormRunResult result = gn_form_run_session(spec);

        if (result == GN_FORM_RUN_ACCEPT) {
            n = std::stoi(values[0]);
            d = std::stoi(values[1]);
            return true;
        }

        if (result == GN_FORM_RUN_ERROR) {
            std::cerr << "Impossibile aprire il form SVD.\n";
        }

        return false;
    }

} // namespace f3_svd_form

namespace f3_svd_pca_form
{
    using fcn_form::write;
    using fcn_form::separator;
    using fcn_form::change_linear;

    std::string f3_svd_pca_factor_value(float value)
    {
        std::ostringstream out;
        out << std::fixed << std::setprecision(2) << value;
        std::string text = out.str();

        while (!text.empty() && text.back() == '0') text.pop_back();
        if (!text.empty() && text.back() == '.') text.pop_back();
        if (text.empty()) return "0";
        return text;
    }

    void f3_svd_pca_mask(const GnFormContext& context)
    {
        const GnFormLayout& layout = context.layout;
        const int width = std::max(1, layout.terminal_columns - 1);
        const int field_column = std::min(43, std::max(34, width - 10));
        const int first_field_row = layout.viewport.top + 4;

        gn_screen_clear();
        gn_screen_cursor_visible(0);

        fcn_form::write(
            layout.header_top,
            1,
            " PCA - progressioni su campioni e dimensioni ",
            width,
            GN_SCREEN_TITLE);

        fcn_form::write(
            layout.header_top + 1,
            3,
            "Parametri base e moltiplicatori dell'esperimento PCA",
            width - 3);

        fcn_form::separator(layout.top_separator_row, layout.terminal_columns);

        int row = layout.viewport.top;
        fcn_form::write(row++, 3,
            "Genera cluster n x d e confronta la PCA variando separatamente",
            width - 3);
        fcn_form::write(row++, 3,
            "numero di campioni e numero di caratteristiche.",
            width - 3);
        fcn_form::write(row++, 3,
            "Un moltiplicatore 0 oppure 1 esclude la relativa progressione.",
            width - 3);

        fcn_form::write(first_field_row,     5, "  Campioni base n",        field_column - 6);
        fcn_form::write(first_field_row + 2, 5, "  Dimensione base d",      field_column - 6);
        fcn_form::write(first_field_row + 4, 5, "  Moltiplicatore n",       field_column - 6);
        fcn_form::write(first_field_row + 6, 5, "  Moltiplicatore d",       field_column - 6);

        fcn_form::separator(layout.bottom_separator_row, layout.terminal_columns);
        fcn_form::separator(layout.status_separator_row, layout.terminal_columns);
    }

    void f3_svd_pca_show(const GnFormContext& context)
    {
        static const char* labels[F3_SVD_PCA_FIELD_COUNT] = {
            "Campioni base n",
            "Dimensione base d",
            "Moltiplicatore n",
            "Moltiplicatore d"
        };

        for (std::size_t i = 0; i < context.field_count; ++i) {
            fcn_form::write(
                context.fields[i].row,
                5,
                std::string(i == context.lab ? "> " : "  ") + labels[i],
                context.fields[i].column - 6);

            fcn_form::write(
                context.fields[i].row,
                context.fields[i].column,
                fcn_form::field_value(context.values[i], context.fields[i].length),
                static_cast<int>(context.fields[i].length),
                GN_SCREEN_FIELD);
        }

        gn_screen_clear_line(context.layout.echo_row);
    }

    void f3_svd_pca_dispdid(const GnFormContext& context)
    {
        static const char* hints[F3_SVD_PCA_FIELD_COUNT] = {
            "n: numero base di campioni, naturale [3..500]",
            "d: numero base di caratteristiche, naturale [3..500]",
            "fattore n: decimale non negativo; 0 o 1 salta la progressione n",
            "fattore d: decimale non negativo; 0 o 1 salta la progressione d"
        };

        const int width = std::max(1, context.layout.terminal_columns - 1);
        fcn_form::write(
            context.layout.hint_row,
            2,
            hints[context.lab],
            width - 2,
            GN_SCREEN_MESSAGE);
    }

    void f3_svd_pca_keyvalid(const GnFormContext& context)
    {
        const int width = std::max(1, context.layout.terminal_columns - 1);

        fcn_form::write(
            context.layout.status_top,
            2,
            "ESC Menu        F1 Help        F10 Esegui",
            width - 2,
            GN_SCREEN_STATUS);
    }

    void f3_svd_pca_message(const GnFormContext& context)
    {
        if (context.message.empty()) return;

        const int width = std::max(1, context.layout.terminal_columns - 1);
        fcn_form::write(
            context.layout.echo_row,
            2,
            context.message,
            width - 2,
            GN_SCREEN_ERROR);
    }

    bool f3_svd_pca_prepare(GnFormContext& context, void*)
    {
        if (context.fields == nullptr ||
            context.values == nullptr ||
            context.field_count != F3_SVD_PCA_FIELD_COUNT)
        {
            return false;
        }

        const int field_column =
            std::min(43, std::max(34, context.layout.terminal_columns - 11));
        const int first_field_row = context.layout.viewport.top + 4;

        context.fields[0] = GnEntrySpec{
            first_field_row,
            field_column,
            GN_FIELD_BOUNDED_NATURAL,
            3,
            3.0,
            500.0,
            1,
            context.layout.echo_row
        };

        context.fields[1] = GnEntrySpec{
            first_field_row + 2,
            field_column,
            GN_FIELD_BOUNDED_NATURAL,
            3,
            3.0,
            500.0,
            1,
            context.layout.echo_row
        };

        // Il limite superiore e' solo tecnico per il campo: la semantica
        // della progressione (0/1 = skip) resta nella business logic PCA.
        context.fields[2] = GnEntrySpec{
            first_field_row + 4,
            field_column,
            GN_FIELD_BOUNDED_DECIMAL,
            6,
            0.0,
            9999.0,
            1,
            context.layout.echo_row
        };

        context.fields[3] = GnEntrySpec{
            first_field_row + 6,
            field_column,
            GN_FIELD_BOUNDED_DECIMAL,
            6,
            0.0,
            9999.0,
            1,
            context.layout.echo_row
        };

        return true;
    }

    void f3_svd_pca_render(const GnFormContext& context, void*)
    {
        if (context.fields == nullptr ||
            context.values == nullptr ||
            context.field_count != F3_SVD_PCA_FIELD_COUNT ||
            context.lab >= context.field_count)
        {
            return;
        }

        f3_svd_pca_mask(context);
        f3_svd_pca_show(context);
        f3_svd_pca_dispdid(context);
        f3_svd_pca_keyvalid(context);
        f3_svd_pca_message(context);

        gn_screen_flush();
    }

    GnFormChangeResult f3_svd_pca_change(
        GnEntryCommand command,
        GnFormContext& context,
        void*)
    {
        // Quattro campi lineari: per ora adotta esplicitamente la policy FCN.
        return fcn_form::change_linear(command, context);
    }

    void f3_svd_pca_help(const GnFormContext& context, void*)
    {
        const int width = std::max(1, context.layout.terminal_columns - 1);
        const std::vector<std::string> lines = {
            "F1 HELP - PCA / progressioni dimensionali",
            "",
            "Obiettivo",
            "  Confrontare la PCA mantenendo una dimensione fissa e facendo",
            "  progredire l'altra a partire dai valori base n e d.",
            "",
            "Parametri",
            "  n         numero base di campioni [3..500]",
            "  d         numero base di caratteristiche [3..500]",
            "  fattore n moltiplicatore della progressione dei campioni",
            "  fattore d moltiplicatore della progressione delle caratteristiche",
            "",
            "  Un fattore 0 oppure 1 indica che quella progressione va saltata.",
            "  I fattori possono essere frazionari (es. 1.05, 1.25).",
            "",
            "Uso del form",
            "  ENTER/TAB e i cursori previsti dalla rotta cambiano campo.",
            "  SPACE modifica il valore; digitazione diretta lo sostituisce.",
            "",
            "F10 conferma i parametri; ESC torna al menu.",
            "",
            "F1, ENTER oppure ESC: ritorno ai parametri"
        };

        gn_screen_clear();
        gn_screen_cursor_visible(0);

        int row = 1;
        for (const std::string& line : lines) {
            if (row > context.layout.terminal_rows) break;
            fcn_form::write(
                row,
                line.empty() ? 1 : 2,
                line,
                line.empty() ? width : width - 2,
                row == 1 ? GN_SCREEN_TITLE : GN_SCREEN_NORMAL);
            ++row;
        }
        gn_screen_flush();

        for (;;) {
            GnKeyEvent event{};
            const GnPollResult result = gn_pump_once(&event);

            if (result == GN_POLL_EMPTY) {
                gn_cooperative_pause();
                continue;
            }
            if (result == GN_POLL_ERROR) return;

            if (event.code == GN_KEY_F1 ||
                event.code == GN_KEY_ENTER ||
                event.code == GN_KEY_ESCAPE)
            {
                return;
            }

            gn_screen_beep();
        }
    }
    bool prompt(F3SvdPcaParams& params)
    {
        std::string values[F3_SVD_PCA_FIELD_COUNT] = {
            std::to_string(params.n),
            std::to_string(params.d),
            f3_svd_pca_factor_value(params.factor_n),
            f3_svd_pca_factor_value(params.factor_d)
        };

        GnFormRunSpec spec;
        spec.layout_options.header_rows = 2;
        spec.layout_options.top_separator = true;
        spec.layout_options.bottom_separator = true;
        spec.layout_options.hint_line = true;
        spec.layout_options.echo_line = true;
        spec.layout_options.status_rows = 1;
        spec.layout_options.min_viewport_rows = 13;
        spec.layout_options.min_viewport_columns = 72;

        spec.values = values;
        spec.field_count = F3_SVD_PCA_FIELD_COUNT;
        spec.prepare = f3_svd_pca_prepare;
        spec.render = f3_svd_pca_render;
        spec.change = f3_svd_pca_change;
        spec.help = f3_svd_pca_help;

        const GnFormRunResult result = gn_form_run_session(spec);

        if (result == GN_FORM_RUN_ACCEPT) {
            params.n = std::stoi(values[0]);
            params.d = std::stoi(values[1]);
            params.factor_n = values[2].empty() ? 0.0f : std::stof(values[2]);
            params.factor_d = values[3].empty() ? 0.0f : std::stof(values[3]);
            return true;
        }

        if (result == GN_FORM_RUN_ERROR) {
            std::cerr << "Impossibile aprire il form PCA.\n";
        }

        return false;
    }

} // namespace f3_svd_pca

namespace f3_svd_an_form {
    namespace {
        constexpr std::size_t FIELD_COUNT = 6;
        constexpr const char* labels[FIELD_COUNT] = {
            "Numero campioni n", "Dimensione d[0]", "Dimensione d[1]",
            "Dimensione d[2]", "Dimensione d[3]", "Seed generatore"
        };
        constexpr const char* hints[FIELD_COUNT] = {
            "n: campioni per ciascuno dei quattro esperimenti [3..500]",
            "d[0]: caratteristiche per il primo esperimento [2..n]",
            "d[1]: caratteristiche per il secondo esperimento [2..n]",
            "d[2]: caratteristiche per il terzo esperimento [2..n]",
            "d[3]: caratteristiche per il quarto esperimento [2..n]",
            "Seed: inizializzazione riproducibile dei cluster [0..999999]"
        };

        void mask(const GnFormContext& ctx, void*) {
            const auto& l = ctx.layout;
            const int width = std::max(1, l.terminal_columns - 1);
            gn_screen_clear();
            gn_screen_cursor_visible(0);
            fcn_form::write(l.header_top, 1,
                " PCA - analisi su quattro dimensioni ", width, GN_SCREEN_TITLE);
            fcn_form::write(l.header_top + 1, 3,
                "Confronto di quattro dataset con n fisso e d variabile",
                width - 3);
            fcn_form::separator(l.top_separator_row, l.terminal_columns);
            fcn_form::write(l.viewport.top, 3,
                "Ogni pannello usa n campioni e una diversa dimensione d.",
                width - 3);
            fcn_form::separator(l.bottom_separator_row, l.terminal_columns);
            fcn_form::separator(l.status_separator_row, l.terminal_columns);
        }

        bool prepare(GnFormContext& ctx, void*) {
            if (!ctx.fields || !ctx.values || ctx.field_count != FIELD_COUNT)
                return false;
            const int col = std::min(54,
                std::max(43, ctx.layout.terminal_columns - 18));
            const int row = ctx.layout.viewport.top + 3;
            for (std::size_t i = 0; i < FIELD_COUNT; ++i) {
                const bool seed = (i == FIELD_COUNT - 1);
                ctx.fields[i] = GnEntrySpec{
                    row + 2 * static_cast<int>(i), col,
                    GN_FIELD_BOUNDED_NATURAL,
                    seed ? std::size_t{6} : std::size_t{3},
                    seed ? 0.0 : (i == 0 ? 3.0 : 2.0),
                    seed ? 999999.0 : 500.0,
                    1, ctx.layout.echo_row
                };
            }
            std::size_t max_len = 0;
            for (std::size_t i = 0; i < FIELD_COUNT; ++i)
                max_len = std::max(max_len, ctx.fields[i].length);
            const int right_col = col + static_cast<int>(max_len) - 1;
            for (std::size_t i = 0; i < FIELD_COUNT; ++i)
                ctx.fields[i].column = right_col -
                    static_cast<int>(ctx.fields[i].length) + 1;
            return true;
        }

        void render(const GnFormContext& ctx, void* data) {
            if (!ctx.fields || !ctx.values ||
                ctx.field_count != FIELD_COUNT || ctx.lab >= FIELD_COUNT)
                return;
            mask(ctx, data);
            for (std::size_t i = 0; i < FIELD_COUNT; ++i) {
                const auto& f = ctx.fields[i];
                fcn_form::write(f.row, 5,
                    std::string(i == ctx.lab ? "> " : "  ") + labels[i],
                    f.column - 6);
                fcn_form::write(f.row, f.column,
                    fcn_form::field_value(ctx.values[i], f.length),
                    static_cast<int>(f.length), GN_SCREEN_FIELD);
            }
            const int width = std::max(1, ctx.layout.terminal_columns - 1);
            gn_screen_clear_line(ctx.layout.echo_row);
            fcn_form::write(ctx.layout.hint_row, 2,
                hints[ctx.lab], width - 2, GN_SCREEN_MESSAGE);
            fcn_form::write(ctx.layout.status_top, 2,
                "ESC Menu     F1 Help     F10 Esegui",
                width - 2, GN_SCREEN_STATUS);
            if (!ctx.message.empty())
                fcn_form::write(ctx.layout.echo_row, 2,
                    ctx.message, width - 2, GN_SCREEN_ERROR);
            gn_screen_flush();
        }

        GnFormChangeResult change(GnEntryCommand command,
                                GnFormContext& ctx, void*) {
            return fcn_form::change_linear(command, ctx);
        }

        void help(const GnFormContext& ctx, void*) {
            std::vector<std::string> lines = {
                "F1 HELP - PCA: analisi per dimensioni",
                "",
                "Quattro esperimenti PCA/SVD con numero campioni n fisso.",
                "Ogni pannello usa la dimensione d[i] corrispondente.",
                "Le dimensioni devono essere almeno 2 e non superiori a n.",
                "Il seed controlla la riproducibilita' dei dati generati.",
                "",
                "F10 esegue; ESC torna al menu.",
                "F1 / ENTER / ESC: ritorno ai parametri."
            };
            gn_screen_clear();
            gn_screen_cursor_visible(0);
            const int width = std::max(1, ctx.layout.terminal_columns - 1);
            int row = 1;
            for (const auto& line : lines) {
                if (row > ctx.layout.terminal_rows) break;
                fcn_form::write(row, 2, line, width - 2,
                    row == 1 ? GN_SCREEN_TITLE : GN_SCREEN_NORMAL);
                ++row;
            }
            gn_screen_flush();
            for (;;) {
                GnKeyEvent event{};
                const GnPollResult result = gn_pump_once(&event);
                if (result == GN_POLL_EMPTY) {
                    gn_cooperative_pause();
                    continue;
                }
                if (result == GN_POLL_ERROR || event.code == GN_KEY_F1 ||
                    event.code == GN_KEY_ENTER || event.code == GN_KEY_ESCAPE)
                    return;
                gn_screen_beep();
            }
        }

        bool validate(GnFormContext& ctx, void*) {
            if (!ctx.values || ctx.field_count != FIELD_COUNT) return false;
            try {
                for (std::size_t i = 0; i < FIELD_COUNT; ++i) {
                    if (ctx.values[i].empty()) {
                        ctx.lab = i;
                        ctx.message = "Campo obbligatorio";
                        return false;
                    }
                }
                const int n = std::stoi(ctx.values[0]);
                for (std::size_t i = 1; i <= 4; ++i) {
                    const int d = std::stoi(ctx.values[i]);
                    if (d > n) {
                        ctx.lab = i;
                        ctx.message = "La dimensione d deve essere <= n";
                        return false;
                    }
                }
            } catch (const std::exception&) {
                ctx.message = "Valore numerico non valido";
                return false;
            }
            return true;
        }
    }

    bool prompt(F3SvdAnParams& params) {
        std::string values[FIELD_COUNT] = {
            std::to_string(params.n), std::to_string(params.d[0]),
            std::to_string(params.d[1]), std::to_string(params.d[2]),
            std::to_string(params.d[3]), std::to_string(params.seed)
        };
        GnFormRunSpec spec{};
        spec.layout_options.header_rows = 2;
        spec.layout_options.top_separator = true;
        spec.layout_options.bottom_separator = true;
        spec.layout_options.hint_line = true;
        spec.layout_options.echo_line = true;
        spec.layout_options.status_rows = 1;
        spec.layout_options.min_viewport_rows = 16;
        spec.layout_options.min_viewport_columns = 80;
        spec.values = values;
        spec.field_count = FIELD_COUNT;
        spec.prepare = prepare;
        spec.render = render;
        spec.change = change;
        spec.help = help;
        spec.validate = validate;

        const auto result = gn_form_run_session(spec);
        if (result != GN_FORM_RUN_ACCEPT) {
            if (result == GN_FORM_RUN_ERROR)
                std::cerr << "Impossibile aprire il form PCA analisi.\n";
            return false;
        }
        params.n = std::stoi(values[0]);
        for (std::size_t i = 0; i < 4; ++i)
            params.d[i] = std::stoi(values[i + 1]);
        params.seed = std::stoi(values[5]);
        return true;
    }
} // namespace f3_svd_an_form

namespace sym_cauchy_form {
    // Simulazione d'esame: form a sei campi per sym_cauchy().
    // Si appoggia ai servizi fcn_form gia' definiti in questo file.

    namespace {
        constexpr std::size_t FIELD_COUNT = 6;
        struct FieldInfo {
            const char* label;
            const char* hint;
            GnFieldType type;
            std::size_t length;
            double minimum;
            double maximum;
        };
        constexpr FieldInfo fields[FIELD_COUNT] = {
            {"Numero nodi n", "n: nodi [2..2000], intervalli = n-1",
                GN_FIELD_BOUNDED_NATURAL, 4, 2, 2000},
            {"Tempo iniziale t0", "t0: [-100..100], indipendente da T",
                GN_FIELD_BOUNDED_DECIMAL, 18, -100, 100},
            {"Tempo finale T", "T: [-100..100], deve essere maggiore di t0",
                GN_FIELD_BOUNDED_DECIMAL, 18, -100, 100},
            {"Valore al bordo x0", "x0: [-100000..100000], usato nelle prove 1 e 2",
                GN_FIELD_BOUNDED_DECIMAL, 18, -100000, 100000},
            {"Coefficiente a_arg", "a_arg: [-2000..2000], costante solo nella prova 3",
                GN_FIELD_BOUNDED_DECIMAL, 18, -2000, 2000},
            {"Forzante f_arg", "f_arg: [-100000..100000], costante solo nella prova 3",
                GN_FIELD_BOUNDED_DECIMAL, 18, -100000, 100000}
        };

        std::string decimal(double value) {
            // Evita la notazione scientifica, non adatta al campo DECIMAL.
            std::ostringstream os;
            os << std::fixed << std::setprecision(14) << value;
            std::string s = os.str();
            const auto dot = s.find('.');
            if (dot != std::string::npos) {
                while (!s.empty() && s.back() == '0') s.pop_back();
                if (!s.empty() && s.back() == '.') s.pop_back();
            }
            return s == "-0" ? "0" : s;
        }

        void mask(const GnFormContext& ctx, void*) {
            const auto& l = ctx.layout;
            const int width = std::max(1, l.terminal_columns - 1);
            gn_screen_clear();
            gn_screen_cursor_visible(0);
            fcn_form::write(l.header_top, 1,
                " Simulazione E1b - Cauchy generalizzato ",
                width, GN_SCREEN_TITLE);
            fcn_form::write(l.header_top + 1, 3,
                "z'(t) = a(t)*z(t) + f(t)  |  tre prove a funzioni fissate",
                width - 3);
            fcn_form::separator(l.top_separator_row, l.terminal_columns);
            fcn_form::write(l.viewport.top, 3,
                "Intervallo [t0,T], n nodi; F1 spiega funzioni e valori al bordo.",
                width - 3);
            fcn_form::separator(l.bottom_separator_row, l.terminal_columns);
            fcn_form::separator(l.status_separator_row, l.terminal_columns);
        }

        bool prepare(GnFormContext& ctx, void*) {
            if (!ctx.fields || !ctx.values || ctx.field_count != FIELD_COUNT)
                return false;
            const int col = std::min(54,
                std::max(45, ctx.layout.terminal_columns - 26));
            const int row = ctx.layout.viewport.top + 2;
            std::size_t longest = 0;
            for (std::size_t i = 0; i < FIELD_COUNT; ++i) {
                const auto& info = fields[i];
                ctx.fields[i] = GnEntrySpec{
                    row + 2 * static_cast<int>(i), col,
                    info.type, info.length, info.minimum, info.maximum,
                    1, ctx.layout.echo_row
                };
                longest = std::max(longest, info.length);
            }
            // GRIMM: stessa colonna di fine campo per tutti gli entry.
            const int right_col = col + static_cast<int>(longest) - 1;
            for (std::size_t i = 0; i < FIELD_COUNT; ++i)
                ctx.fields[i].column = right_col -
                    static_cast<int>(ctx.fields[i].length) + 1;
            return true;
        }

        void render(const GnFormContext& ctx, void* data) {
            if (!ctx.fields || !ctx.values ||
                ctx.field_count != FIELD_COUNT || ctx.lab >= FIELD_COUNT)
                return;
            mask(ctx, data);
            for (std::size_t i = 0; i < FIELD_COUNT; ++i) {
                const auto& f = ctx.fields[i];
                fcn_form::write(f.row, 5,
                    std::string(i == ctx.lab ? "> " : "  ") + fields[i].label,
                    f.column - 6);
                fcn_form::write(f.row, f.column,
                    fcn_form::field_value(ctx.values[i], f.length),
                    static_cast<int>(f.length), GN_SCREEN_FIELD);
            }
            gn_screen_clear_line(ctx.layout.echo_row);
            const int width = std::max(1, ctx.layout.terminal_columns - 1);
            fcn_form::write(ctx.layout.hint_row, 2, fields[ctx.lab].hint,
                            width - 2, GN_SCREEN_MESSAGE);
            fcn_form::write(ctx.layout.status_top, 2,
                "ESC Menu      F1 Help (2 pagine)      F10 Esegui",
                width - 2, GN_SCREEN_STATUS);
            if (!ctx.message.empty())
                fcn_form::write(ctx.layout.echo_row, 2, ctx.message,
                                width - 2, GN_SCREEN_ERROR);
            gn_screen_flush();
        }

        GnFormChangeResult change(
            GnEntryCommand command, GnFormContext& ctx, void*) {
            return fcn_form::change_linear(command, ctx);
        }

        void help(const GnFormContext& ctx, void*) {
            // Due schermate per documentare TUTTI gli esperimenti senza
            // troncare il testo nelle consuete 24 righe del terminale.
            const std::vector<std::string> page1 = {
                "E1b - Cauchy generalizzato  [1/2]  ESPERIMENTI", "",
                "Problema: z'(t) = a(t)*z(t) + f(t)",
                "n NODI uniformi in [t0,T]; h=(T-t0)/(n-1).", "",
                "Prova 1 - matrice + curva (pannelli 0 e 1):",
                "  a(t)=0; f(t)=1/(1+sin(t)^2).",
                "  Schema BACKWARD: il valore x0 e' imposto in T!", "",
                "Prova 2 - curva (pannello 2):",
                "  a(t)=cos(t); f(t)=1/(1+sin(t)^2).",
                "  Schema FORWARD: z(t0)=x0.", "",
                "Prova 3 - curva (pannello 3):",
                "  a(t)=a_arg, f(t)=f_arg (costanti).",
                "  Schema FORWARD: z(t0)=1, NON x0.", "",
                "Le tre prove sono fissate nel chiamante sym_cauchy().",
                "Non esiste ancora la scelta delle funzioni da form."
            };
            const std::vector<std::string> page2 = {
                "E1b - Cauchy generalizzato  [2/2]  PARAMETRI/API", "",
                "n: nodi [2..2000]. t0,T: estremi indipendenti, T>t0.",
                "x0: valore di bordo per le prove 1 e 2 (non prova 3).",
                "a_arg e f_arg: costanti usate solo nella prova 3.", "",
                "matrix_build_cauchy riceve callback:",
                "  double (*at)(double) per a(t)",
                "  double (*ft)(double) per f(t)",
                "Passando f_const, il costruttore usa a_arg/f_arg",
                "come valore costante, anziche' valutare il callback.",
                "nullptr e' interpretato come funzione nulla.",
                "backw=false: condizione in t0, matrice inferiore.",
                "backw=true:  condizione in T, matrice superiore.", "",
                "I limiti delle caselle sono vincoli della UI, non",
                "ipotesi matematiche sui coefficienti dell'ODE.", "",
                "F10: esegui. ESC nel form: menu."
            };
            std::size_t page = 0;
            for (;;) {
                gn_screen_clear();
                gn_screen_cursor_visible(0);
                const auto& lines = page == 0 ? page1 : page2;
                const int width = std::max(1, ctx.layout.terminal_columns - 1);
                int row = 1;
                for (const auto& line : lines) {
                    if (row >= ctx.layout.terminal_rows - 2) break;
                    fcn_form::write(row, 2, line, width - 2,
                        row == 1 ? GN_SCREEN_TITLE : GN_SCREEN_NORMAL);
                    ++row;
                }
                fcn_form::write(ctx.layout.terminal_rows - 1, 2,
                    "INVIO/F1: cambia pagina       ESC: ritorna al form",
                    width - 2, GN_SCREEN_STATUS);
                gn_screen_flush();
                for (;;) {
                    GnKeyEvent ev{};
                    const auto result = gn_pump_once(&ev);
                    if (result == GN_POLL_EMPTY) {
                        gn_cooperative_pause();
                        continue;
                    }
                    if (result == GN_POLL_ERROR || ev.code == GN_KEY_ESCAPE)
                        return;
                    if (ev.code == GN_KEY_ENTER || ev.code == GN_KEY_F1) {
                        page = 1 - page;
                        break;
                    }
                    gn_screen_beep();
                }
            }
        }

        bool validate(GnFormContext& ctx, void*) {
            if (!ctx.values) return false;
            for (std::size_t i = 0; i < FIELD_COUNT; ++i) {
                try {
                    if (ctx.values[i].empty()) throw std::invalid_argument("empty");
                    std::size_t consumed = 0;
                    const double v = std::stod(ctx.values[i], &consumed);
                    if (consumed != ctx.values[i].size() ||
                        !std::isfinite(v) || v < fields[i].minimum ||
                        v > fields[i].maximum)
                        throw std::out_of_range("bounds");
                } catch (const std::exception&) {
                    ctx.lab = i;
                    ctx.message = "Campo vuoto, non numerico o fuori intervallo";
                    return false;
                }
            }
            if (!(std::stod(ctx.values[2]) > std::stod(ctx.values[1]))) {
                ctx.lab = 2;
                ctx.message = "L'estremo finale T deve essere > t0";
                return false;
            }
            return true;
        }
    } // namespace anonimo

    bool prompt(SymCauchyParams& p) {
        std::string values[FIELD_COUNT] = {
            std::to_string(p.n), decimal(p.t0), decimal(p.T),
            decimal(p.x0), decimal(p.a_arg), decimal(p.f_arg)
        };
        GnFormRunSpec spec{};
        spec.layout_options.header_rows = 2;
        spec.layout_options.top_separator = true;
        spec.layout_options.bottom_separator = true;
        spec.layout_options.hint_line = true;
        spec.layout_options.echo_line = true;
        spec.layout_options.status_rows = 1;
        spec.layout_options.min_viewport_rows = 16;
        spec.layout_options.min_viewport_columns = 80;
        spec.values = values;
        spec.field_count = FIELD_COUNT;
        spec.prepare = prepare;
        spec.render = render;
        spec.change = change;
        spec.help = help;
        spec.validate = validate;
        const GnFormRunResult result = gn_form_run_session(spec);
        if (result != GN_FORM_RUN_ACCEPT) {
            if (result == GN_FORM_RUN_ERROR)
                std::cerr << "Impossibile aprire il form Cauchy E1b.\n";
            return false;
        }
        // Commit atomico: ESC non cambia la struct del chiamante.
        p.n = std::stoi(values[0]);
        p.t0 = std::stod(values[1]);
        p.T = std::stod(values[2]);
        p.x0 = std::stod(values[3]);
        p.a_arg = std::stod(values[4]);
        p.f_arg = std::stod(values[5]);
        return true;
    }
} // namespace sym_cauchy_form

// Simulazione E1c - un campo, implementazione privata al prompt.
// Richiede i servizi fcn_form e GNPORT gia' usati negli altri form.
namespace sym_hhalpha_form {
    namespace {
        constexpr std::size_t FIELD_COUNT = 1;
        constexpr int N_MIN = 3;
        constexpr int N_MAX = 100; // limite del vecchio input; n=1,2 non calcola nulla

        void mask(const GnFormContext& ctx, void*) {
            const auto& l = ctx.layout;
            const int width = std::max(1, l.terminal_columns - 1);
            gn_screen_clear();
            gn_screen_cursor_visible(0);
            fcn_form::write(l.header_top, 1,
                " Simulazione E1c - riflessione di Householder ",
                width, GN_SCREEN_TITLE);
            fcn_form::write(l.header_top + 1, 3,
                "Monitoraggio del primo elemento del vettore riflesso",
                width - 3);
            fcn_form::separator(l.top_separator_row, l.terminal_columns);
            fcn_form::write(l.viewport.top, 3,
                "Vettori alternati +/-1, dimensioni i = 2,...,n-1. F1: dettagli.",
                width - 3);
            fcn_form::separator(l.bottom_separator_row, l.terminal_columns);
            fcn_form::separator(l.status_separator_row, l.terminal_columns);
        }

        bool prepare(GnFormContext& ctx, void*) {
            if (!ctx.fields || !ctx.values || ctx.field_count != FIELD_COUNT)
                return false;
            const int right_col = std::min(67,
                std::max(43, ctx.layout.terminal_columns - 12));
            ctx.fields[0] = GnEntrySpec{
                ctx.layout.viewport.top + 4, right_col - 2,
                GN_FIELD_BOUNDED_NATURAL, 3, N_MIN, N_MAX,
                1, ctx.layout.echo_row
            };
            return true;
        }

        void render(const GnFormContext& ctx, void* data) {
            if (!ctx.fields || !ctx.values ||
                ctx.field_count != FIELD_COUNT || ctx.lab >= FIELD_COUNT)
                return;
            mask(ctx, data);
            const auto& f = ctx.fields[0];
            fcn_form::write(f.row, 5, "> Dimensione massima n", f.column - 6);
            fcn_form::write(f.row, f.column,
                fcn_form::field_value(ctx.values[0], f.length),
                static_cast<int>(f.length), GN_SCREEN_FIELD);
            gn_screen_clear_line(ctx.layout.echo_row);
            const int width = std::max(1, ctx.layout.terminal_columns - 1);
            fcn_form::write(ctx.layout.hint_row, 2,
                "n: 3..100; prova su dimensioni da 2 a n-1",
                width - 2, GN_SCREEN_MESSAGE);
            fcn_form::write(ctx.layout.status_top, 2,
                "ESC Menu      F1 Help      F10 Esegui",
                width - 2, GN_SCREEN_STATUS);
            if (!ctx.message.empty())
                fcn_form::write(ctx.layout.echo_row, 2, ctx.message,
                                width - 2, GN_SCREEN_ERROR);
            gn_screen_flush();
        }

        GnFormChangeResult change(
            GnEntryCommand command, GnFormContext& ctx, void*) {
            return fcn_form::change_linear(command, ctx);
        }

        void help(const GnFormContext& ctx, void*) {
            gn_screen_clear();
            gn_screen_cursor_visible(0);
            const std::vector<std::string> lines = {
                "E1c - Monitoraggio di Householder", "",
                "Il parametro n stabilisce la dimensione massima dei vettori usati",
                "per verificare il comportamento del riflettore di Householder.",
                "Per ogni i da 2 a n-1 si costruisce un vettore di",
                "dimensione i con componenti 1,-1,1,-1,... .",
                "Si forma il riflettore H e si calcola w = H*v.",
                "Il grafico mostra w[0] in funzione della dimensione i.", "",
                "Il riflettore e' ortogonale: ||H*v||2 = ||v||2.",
                "Per il vettore alternato ||v||2 = sqrt(i),",
                "e il primo componente riflesso e' w[0] = -sqrt(i).", "",
                "Se n >= 7, per i=6 si stampano la matrice H e",
                "l'esito del controllo di ortogonalita'.", "",
                "n = 100 di default; campo ammesso 3..100.",
                "Le posizioni 0 e 1 negli array del grafico sono",
                "segnaposto e NON rappresentano prove numeriche.", "",
                "Il report numerico e' stampato nella console:",
                "dopo il grafico, INVIO ritorna al form.", "",
                "F10: esegui; ESC: torna al menu."
            };
            const int width = std::max(1, ctx.layout.terminal_columns - 1);
            int row = 1;
            for (const auto& line : lines) {
                if (row >= ctx.layout.terminal_rows - 2) break;
                fcn_form::write(row, 2, line, width - 2,
                    row == 1 ? GN_SCREEN_TITLE : GN_SCREEN_NORMAL);
                ++row;
            }
            fcn_form::write(ctx.layout.terminal_rows - 1, 2,
                "ESC: ritorna al form", width - 2, GN_SCREEN_STATUS);
            gn_screen_flush();
            for (;;) {
                GnKeyEvent ev{};
                const auto result = gn_pump_once(&ev);
                if (result == GN_POLL_EMPTY) {
                    gn_cooperative_pause();
                    continue;
                }
                if (result == GN_POLL_ERROR || ev.code == GN_KEY_ESCAPE ||
                    ev.code == GN_KEY_ENTER || ev.code == GN_KEY_F1)
                    return;
                gn_screen_beep();
            }
        }

        bool validate(GnFormContext& ctx, void*) {
            if (!ctx.values) return false;
            try {
                std::size_t consumed = 0;
                const int n = std::stoi(ctx.values[0], &consumed);
                if (consumed == ctx.values[0].size() &&
                    n >= N_MIN && n <= N_MAX)
                    return true;
            } catch (const std::exception&) {
                // Il messaggio viene assegnato sotto.
            }
            ctx.lab = 0;
            ctx.message = "n deve essere un intero compreso tra 3 e 100";
            return false;
        }
    } // namespace anonimo

    bool prompt(SymHHAlphaParams& p) {
        std::string values[FIELD_COUNT] = {std::to_string(p.n)};
        GnFormRunSpec spec{};
        spec.layout_options.header_rows = 2;
        spec.layout_options.top_separator = true;
        spec.layout_options.bottom_separator = true;
        spec.layout_options.hint_line = true;
        spec.layout_options.echo_line = true;
        spec.layout_options.status_rows = 1;
        spec.layout_options.min_viewport_rows = 10;
        spec.layout_options.min_viewport_columns = 80;
        spec.values = values;
        spec.field_count = FIELD_COUNT;
        spec.prepare = prepare;
        spec.render = render;
        spec.change = change;
        spec.help = help;
        spec.validate = validate;

        const GnFormRunResult result = gn_form_run_session(spec);
        if (result != GN_FORM_RUN_ACCEPT) {
            if (result == GN_FORM_RUN_ERROR)
                std::cerr << "Impossibile aprire il form Householder E1c.\n";
            return false;
        }
        p.n = std::stoi(values[0]);
        return true;
    }
} // namespace sym_hhalpha_form

namespace ode_multi_form {
    constexpr std::size_t MAX_FIELDS = 11;
    enum class Kind { Euler, Osc2D, LotkaV };

    struct Field {
        const char* label;
        const char* hint;
        GnFieldType type;
        std::size_t length;
        double min_value;
        double max_value;
    };
    struct Config {
        const char* title;
        const char* subtitle;
        const char* description;
        Kind kind;
        std::size_t count;
        Field fields[MAX_FIELDS];
    };

    std::string decimal(double x) {
        std::ostringstream os;
        os << std::setprecision(10) << x;
        return os.str();
    }
    void mask(const GnFormContext& ctx, void* user_data) {
        const auto& cfg = *static_cast<const Config*>(user_data);
        const auto& l = ctx.layout;
        const int w = std::max(1, l.terminal_columns - 1);
        gn_screen_clear();
        gn_screen_cursor_visible(0);
        fcn_form::write(l.header_top, 1, cfg.title, w, GN_SCREEN_TITLE);
        fcn_form::write(l.header_top + 1, 3, cfg.subtitle, w - 3);
        fcn_form::separator(l.top_separator_row, l.terminal_columns);
        fcn_form::write(l.viewport.top, 3, cfg.description, w - 3);
        fcn_form::separator(l.bottom_separator_row, l.terminal_columns);
        fcn_form::separator(l.status_separator_row, l.terminal_columns);
    }
    bool prepare(GnFormContext& ctx, void* user_data) {
        if (!user_data || !ctx.fields || !ctx.values) return false;
        const auto& cfg = *static_cast<const Config*>(user_data);
        if (cfg.count == 0 || cfg.count > MAX_FIELDS ||
            ctx.field_count != cfg.count) return false;
        const int first_col = std::min(59, std::max(48, ctx.layout.terminal_columns - 23));
        const int first_row = ctx.layout.viewport.top + 1;
        std::size_t max_length = 0;
        for (std::size_t i = 0; i < cfg.count; ++i) {
            const auto& f = cfg.fields[i];
            ctx.fields[i] = GnEntrySpec{
                first_row + static_cast<int>(i), first_col,
                f.type, f.length, f.min_value, f.max_value,
                1, ctx.layout.echo_row
            };
            max_length = std::max(max_length, f.length);
        }
        // GRIMM: stesso bordo destro, una sola lunghezza per campo.
        const int right_col = first_col + static_cast<int>(max_length) - 1;
        for (std::size_t i = 0; i < cfg.count; ++i)
            ctx.fields[i].column = right_col -
                static_cast<int>(ctx.fields[i].length) + 1;
        return true;
    }
    void render(const GnFormContext& ctx, void* user_data) {
        if (!user_data || !ctx.fields || !ctx.values ||
            ctx.lab >= ctx.field_count) return;
        const auto& cfg = *static_cast<const Config*>(user_data);
        if (ctx.field_count != cfg.count) return;
        mask(ctx, user_data);
        for (std::size_t i = 0; i < cfg.count; ++i) {
            const auto& field = ctx.fields[i];
            fcn_form::write(field.row, 5,
                std::string(i == ctx.lab ? "> " : "  ") + cfg.fields[i].label,
                field.column - 6);
            fcn_form::write(field.row, field.column,
                fcn_form::field_value(ctx.values[i], field.length),
                static_cast<int>(field.length), GN_SCREEN_FIELD);
        }
        gn_screen_clear_line(ctx.layout.echo_row);
        const int w = std::max(1, ctx.layout.terminal_columns - 1);
        fcn_form::write(ctx.layout.hint_row, 2,
            cfg.fields[ctx.lab].hint, w - 2, GN_SCREEN_MESSAGE);
        fcn_form::write(ctx.layout.status_top, 2,
            "ESC Menu      F1 Help      F10 Esegui", w - 2, GN_SCREEN_STATUS);
        if (!ctx.message.empty())
            fcn_form::write(ctx.layout.echo_row, 2,
                ctx.message, w - 2, GN_SCREEN_ERROR);
        gn_screen_flush();
    }
    GnFormChangeResult change(GnEntryCommand cmd, GnFormContext& ctx, void*) {
        return fcn_form::change_linear(cmd, ctx);
    }
    void help(const GnFormContext& ctx, void* user_data) {
        const auto& cfg = *static_cast<const Config*>(user_data);
        std::vector<std::string> lines{
            std::string("F1 HELP - ") + cfg.title, "",
            cfg.description, "",
            "N1..N4 sono numeri di INTERVALLI (nodi = N+1).",
            "Le quattro risoluzioni vanno in ordine crescente.", ""
        };
        for (std::size_t i = 0; i < cfg.count; ++i)
            lines.push_back(std::string("  ") + cfg.fields[i].hint);
        if (cfg.kind == Kind::Osc2D) {
            lines.push_back("Oscillatore: sia libero sia smorzato.");
            lines.push_back("Per la soluzione esatta: 0 <= gamma < omega.");
        }
        if (cfg.kind == Kind::LotkaV)
            lines.push_back("Lotka-Volterra: coefficienti positivi.");
        lines.push_back("F10 esegue. ESC ritorna al menu.");
        lines.push_back("F1 / INVIO / ESC: ritorno ai parametri.");
        gn_screen_clear();
        gn_screen_cursor_visible(0);
        const int w = std::max(1, ctx.layout.terminal_columns - 1);
        int row = 1;
        for (const auto& s : lines) {
            if (row > ctx.layout.terminal_rows) break;
            const GnScreenRole role = row == 1 ? GN_SCREEN_TITLE : GN_SCREEN_NORMAL;
            fcn_form::write(row, 2, s, w - 2, role);
            ++row;
        }
        gn_screen_flush();
        for (;;) {
            GnKeyEvent event{};
            const auto result = gn_pump_once(&event);
            if (result == GN_POLL_EMPTY) {
                gn_cooperative_pause();
                continue;
            }
            if (result == GN_POLL_ERROR ||
                event.code == GN_KEY_F1 || event.code == GN_KEY_ENTER ||
                event.code == GN_KEY_ESCAPE) return;
            gn_screen_beep();
        }
    }
    bool validate(GnFormContext& ctx, void* user_data) {
        if (!ctx.values || !user_data) return false;
        const auto& cfg = *static_cast<const Config*>(user_data);
        double v[MAX_FIELDS]{};
        for (std::size_t i = 0; i < cfg.count; ++i) {
            try {
                if (ctx.values[i].empty()) throw std::invalid_argument("empty");
                std::size_t count = 0;
                v[i] = std::stod(ctx.values[i], &count);
                if (count != ctx.values[i].size() ||
                    !(v[i] >= cfg.fields[i].min_value &&
                      v[i] <= cfg.fields[i].max_value))
                    throw std::out_of_range("value");
            } catch (const std::exception&) {
                ctx.lab = i;
                ctx.message = "Valore non valido o fuori intervallo";
                return false;
            }
        }
        for (std::size_t i = 1; i < 4; ++i) {
            if (!(v[i] > v[i-1])) {
                ctx.lab = i;
                ctx.message = "Impostare N1 < N2 < N3 < N4";
                return false;
            }
        }
        if (cfg.kind == Kind::Osc2D && !(v[8] < v[7])) {
            ctx.lab = 8;
            ctx.message = "Per la soluzione esatta: gamma < omega";
            return false;
        }
        return true;
    }
    bool run(Config& cfg, std::string* values) {
        GnFormRunSpec spec{};
        spec.layout_options.header_rows = 2;
        spec.layout_options.top_separator = true;
        spec.layout_options.bottom_separator = true;
        spec.layout_options.hint_line = true;
        spec.layout_options.echo_line = true;
        spec.layout_options.status_rows = 1;
        spec.layout_options.min_viewport_rows = 14;
        spec.layout_options.min_viewport_columns = 80;
        spec.values = values;
        spec.field_count = cfg.count;
        spec.user_data = &cfg;
        spec.prepare = prepare;
        spec.render = render;
        spec.change = change;
        spec.help = help;
        spec.validate = validate;
        const auto result = gn_form_run_session(spec);
        if (result == GN_FORM_RUN_ERROR)
            std::cerr << "Errore sessione form ODE.\n";
        return result == GN_FORM_RUN_ACCEPT;
    }
}

namespace ode_euler_form {
    bool prompt(OdeEulerParams& p) {
        static ode_multi_form::Config cfg{
            " ODE scalari - Euler, Heun, RK4 ",
            "Confronto per decadimento esponenziale e logistica",
            "Quattro griglie e condizioni iniziali. t0 = 0.",
            ode_multi_form::Kind::Euler, 6, {
                {"Intervalli N1", "N1: 2..800", GN_FIELD_BOUNDED_NATURAL, 3, 2, 800},
                {"Intervalli N2", "N2: 2..800", GN_FIELD_BOUNDED_NATURAL, 3, 2, 800},
                {"Intervalli N3", "N3: 2..800", GN_FIELD_BOUNDED_NATURAL, 3, 2, 800},
                {"Intervalli N4", "N4: 2..800", GN_FIELD_BOUNDED_NATURAL, 3, 2, 800},
                {"Tempo finale b", "b: 0.1..30", GN_FIELD_BOUNDED_DECIMAL, 10, 0.1, 30},
                {"Condizione y0", "y0: 0.01..9.99 (logistica K=10)",
                    GN_FIELD_BOUNDED_DECIMAL, 10, 0.01, 9.99}
            }
        };
        std::string v[] = {
            std::to_string(p.N[0]), std::to_string(p.N[1]),
            std::to_string(p.N[2]), std::to_string(p.N[3]),
            ode_multi_form::decimal(p.b), ode_multi_form::decimal(p.y0)
        };
        if (!ode_multi_form::run(cfg, v)) return false;
        for (std::size_t i = 0; i < 4; ++i) p.N[i] = std::stoi(v[i]);
        p.b = std::stod(v[4]); p.y0 = std::stod(v[5]);
        return true;
    }
}
namespace ode_osc2d_form {
    bool prompt(OdeOsc2DParams& p) {
        static ode_multi_form::Config cfg{
            " ODE vettoriali - oscillatore 2D ",
            "RK4 libero e smorzato; soluzioni esatte e fase",
            "Quattro griglie, condizioni iniziali e parametri. t0 = 0.",
            ode_multi_form::Kind::Osc2D, 9, {
                {"Intervalli N1", "N1: 2..800", GN_FIELD_BOUNDED_NATURAL, 3, 2, 800},
                {"Intervalli N2", "N2: 2..800", GN_FIELD_BOUNDED_NATURAL, 3, 2, 800},
                {"Intervalli N3", "N3: 2..800", GN_FIELD_BOUNDED_NATURAL, 3, 2, 800},
                {"Intervalli N4", "N4: 2..800", GN_FIELD_BOUNDED_NATURAL, 3, 2, 800},
                {"Tempo finale b", "b: 0.1..30", GN_FIELD_BOUNDED_DECIMAL, 10, 0.1, 30},
                {"Posizione iniziale q0", "q0: -10..10", GN_FIELD_BOUNDED_DECIMAL, 10, -10, 10},
                {"Velocita iniziale p0", "p0: -10..10", GN_FIELD_BOUNDED_DECIMAL, 10, -10, 10},
                {"Frequenza omega", "omega: 0.1..10", GN_FIELD_BOUNDED_DECIMAL, 10, 0.1, 10},
                {"Smorzamento gamma", "gamma: 0..9.99, gamma < omega",
                    GN_FIELD_BOUNDED_DECIMAL, 10, 0, 9.99}
            }
        };
        std::string v[] = {
            std::to_string(p.N[0]), std::to_string(p.N[1]),
            std::to_string(p.N[2]), std::to_string(p.N[3]),
            ode_multi_form::decimal(p.b), ode_multi_form::decimal(p.q0),
            ode_multi_form::decimal(p.p0), ode_multi_form::decimal(p.omega),
            ode_multi_form::decimal(p.gamma)
        };
        if (!ode_multi_form::run(cfg, v)) return false;
        for (std::size_t i = 0; i < 4; ++i) p.N[i] = std::stoi(v[i]);
        p.b = std::stod(v[4]); p.q0 = std::stod(v[5]);
        p.p0 = std::stod(v[6]); p.omega = std::stod(v[7]);
        p.gamma = std::stod(v[8]);
        return true;
    }
}
namespace ode_lotkav_form {
    bool prompt(OdeLotkaVParams& p) {
        static ode_multi_form::Config cfg{
            " ODE - Lotka Volterra ",
            "Predatori e prede: piano delle fasi con Euler",
            "Quattro griglie; popolazioni iniziali; coefficienti del modello.",
            ode_multi_form::Kind::LotkaV, 11, {
                {"Intervalli N1", "N1: 2..800", GN_FIELD_BOUNDED_NATURAL, 3, 2, 800},
                {"Intervalli N2", "N2: 2..800", GN_FIELD_BOUNDED_NATURAL, 3, 2, 800},
                {"Intervalli N3", "N3: 2..800", GN_FIELD_BOUNDED_NATURAL, 3, 2, 800},
                {"Intervalli N4", "N4: 2..800", GN_FIELD_BOUNDED_NATURAL, 3, 2, 800},
                {"Tempo finale b", "b: 0.1..30", GN_FIELD_BOUNDED_DECIMAL, 10, 0.1, 30},
                {"Prede iniziali q0", "q0: 0.01..10", GN_FIELD_BOUNDED_DECIMAL, 10, 0.01, 10},
                {"Predatori iniziali p0", "p0: 0.01..10", GN_FIELD_BOUNDED_DECIMAL, 10, 0.01, 10},
                {"Alpha crescita prede", "alpha: 0.01..10", GN_FIELD_BOUNDED_DECIMAL, 10, 0.01, 10},
                {"Beta predazione", "beta: 0.01..10", GN_FIELD_BOUNDED_DECIMAL, 10, 0.01, 10},
                {"Gamma mortalita", "gamma: 0.01..10", GN_FIELD_BOUNDED_DECIMAL, 10, 0.01, 10},
                {"Delta riproduzione", "delta: 0.01..10", GN_FIELD_BOUNDED_DECIMAL, 10, 0.01, 10}
            }
        };
        std::string v[] = {
            std::to_string(p.N[0]), std::to_string(p.N[1]),
            std::to_string(p.N[2]), std::to_string(p.N[3]),
            ode_multi_form::decimal(p.b), ode_multi_form::decimal(p.q0),
            ode_multi_form::decimal(p.p0), ode_multi_form::decimal(p.alpha),
            ode_multi_form::decimal(p.beta), ode_multi_form::decimal(p.gamma),
            ode_multi_form::decimal(p.delta)
        };
        if (!ode_multi_form::run(cfg, v)) return false;
        for (std::size_t i = 0; i < 4; ++i) p.N[i] = std::stoi(v[i]);
        p.b = std::stod(v[4]); p.q0 = std::stod(v[5]);
        p.p0 = std::stod(v[6]); p.alpha = std::stod(v[7]);
        p.beta = std::stod(v[8]); p.gamma = std::stod(v[9]);
        p.delta = std::stod(v[10]);
        return true;
    }
}

// Form GNPORT per al_qr(): 2 campi, unico punto d'ingresso pubblico.
namespace al_qr_form {
    namespace {
        constexpr std::size_t FIELD_COUNT = 2;
        constexpr int N_MIN = 3;
        constexpr int N_MAX = 200;
        constexpr int D_MIN = 3;
        void mask(const GnFormContext& ctx, void*) {
            const auto& l = ctx.layout;
            const int width = std::max(1, l.terminal_columns - 1);
            gn_screen_clear();
            gn_screen_cursor_visible(0);
            fcn_form::write(l.header_top, 1,
                " QR di Householder - minimi quadrati ", width, GN_SCREEN_TITLE);
            fcn_form::write(l.header_top + 1, 3,
                "A in R^(n x d): n righe (misure), d colonne (feature)", width - 3);
            fcn_form::separator(l.top_separator_row, l.terminal_columns);
            fcn_form::write(l.viewport.top, 3,
                "Matrice tall: n >= d. F1: QR completa e residuo LS.", width - 3);
            fcn_form::separator(l.bottom_separator_row, l.terminal_columns);
            fcn_form::separator(l.status_separator_row, l.terminal_columns);
        }

        bool prepare(GnFormContext& ctx, void*) {
            if (!ctx.fields || !ctx.values || ctx.field_count != FIELD_COUNT)
                return false;
            const int right_col = std::min(67,
                std::max(43, ctx.layout.terminal_columns - 12));
            const int top = ctx.layout.viewport.top;
            // Allineamento destro comune, come negli altri form GRIMM/GNPORT.
            ctx.fields[0] = GnEntrySpec{top + 3, right_col - 2,
                GN_FIELD_BOUNDED_NATURAL, 3, N_MIN, N_MAX,
                1, ctx.layout.echo_row};

            ctx.fields[1] = GnEntrySpec{top + 5, right_col - 2,
                GN_FIELD_BOUNDED_NATURAL, 3, D_MIN, N_MAX,
                1, ctx.layout.echo_row};
            return true;
        }

        void render(const GnFormContext& ctx, void* data) {
            if (!ctx.fields || !ctx.values || ctx.field_count != FIELD_COUNT ||
                ctx.lab >= FIELD_COUNT)
                return;
            mask(ctx, data);
            const char* labels[FIELD_COUNT] = {
                "> Numero righe n (osservazioni)",
                "> Numero colonne d (feature)"
            };
            const int width = std::max(1, ctx.layout.terminal_columns - 1);
            for (std::size_t i = 0; i < FIELD_COUNT; ++i) {
                const auto& f = ctx.fields[i];
                fcn_form::write(f.row, 5, labels[i], f.column - 6);
                fcn_form::write(f.row, f.column,
                    fcn_form::field_value(ctx.values[i], f.length),
                    static_cast<int>(f.length), GN_SCREEN_FIELD);
            }
            gn_screen_clear_line(ctx.layout.echo_row);
            fcn_form::write(ctx.layout.hint_row, 2,
                ctx.lab == 0 ? "n: 3..200; numero di equazioni / misure"
                            : "d: 3..n; colonne / incognite, non superiori alle righe",
                width - 2, GN_SCREEN_MESSAGE);
            fcn_form::write(ctx.layout.status_top, 2,
                "ESC Menu      F1 Help      F10 Esegui", width - 2, GN_SCREEN_STATUS);
            if (!ctx.message.empty())
                fcn_form::write(ctx.layout.echo_row, 2, ctx.message,
                    width - 2, GN_SCREEN_ERROR);
            gn_screen_flush();
        }

        GnFormChangeResult change(
            GnEntryCommand command, GnFormContext& ctx, void*) {
            return fcn_form::change_linear(command, ctx);
        }

        void help(const GnFormContext& ctx, void*) {
            gn_screen_clear();
            gn_screen_cursor_visible(0);
            const std::vector<std::string> lines = {
                "QR di Householder e minimi quadrati", "",
                "CONVENZIONE DI al_qr: A ha n righe e d colonne (n x d).",
                "n: numero di osservazioni / equazioni, da 3 a 200.",
                "d: numero di feature / incognite, da 3 a n.",
                "Per i minimi quadrati implementati: n >= d (matrice tall).", "",
                "QR completa: A = Q R, Q di ordine n e R di taglia n x d.",
                "Se A ha rango colonna pieno, R = [R1; 0], R1 d x d.",
                "Si risolve R1*x = c, con c prime d componenti di Q^T*b.",
                "Le restanti n-d componenti danno la norma del residuo LS.", "",
                "Prova 1: b casuale, verifica ||A-QR|| e ||Ax-b||.",
                "Prova 2: b = A*x_true + rumore, verifica recupero di x.",
                "Stima del condizionamento da autovalori di A^T A.",
                "Gli algoritmi numerici non sono modificati dal form.", "",
                "I risultati sono stampati in console; INVIO torna al form.",
                "F10 esegue, ESC torna al menu."
            };
            const int width = std::max(1, ctx.layout.terminal_columns - 1);
            int row = 1;
            for (const auto& line : lines) {
                if (row >= ctx.layout.terminal_rows - 2) break;
                fcn_form::write(row, 2, line, width - 2,
                    row == 1 ? GN_SCREEN_TITLE : GN_SCREEN_NORMAL);
                ++row;
            }
            fcn_form::write(ctx.layout.terminal_rows - 1, 2,
                "ESC: ritorna al form", width - 2, GN_SCREEN_STATUS);
            gn_screen_flush();
            for (;;) {
                GnKeyEvent ev{};
                const auto result = gn_pump_once(&ev);
                if (result == GN_POLL_EMPTY) {
                    gn_cooperative_pause();
                    continue;
                }
                if (result == GN_POLL_ERROR || ev.code == GN_KEY_ESCAPE ||
                    ev.code == GN_KEY_ENTER || ev.code == GN_KEY_F1)
                    return;
                gn_screen_beep();
            }
        }

        bool validate(GnFormContext& ctx, void*) {
            if (!ctx.values) return false;
            int n = 0;
            int d = 0;
            try {
                std::size_t used_n = 0, used_d = 0;
                n = std::stoi(ctx.values[0], &used_n);
                d = std::stoi(ctx.values[1], &used_d);
                if (used_n != ctx.values[0].size() ||
                    n < N_MIN || n > N_MAX) {
                    ctx.lab = 0;
                    ctx.message = "n: numero di righe compreso tra 3 e 200";
                    return false;
                }
                if (used_d != ctx.values[1].size() ||
                    d < D_MIN || d > n) {
                    ctx.lab = 1;
                    ctx.message = "d: numero di colonne tra 3 e n (n >= d)";
                    return false;
                }
                return true;
            } catch (const std::exception&) {
                ctx.lab = 0;
                ctx.message = "n e d devono essere interi validi (3 <= d <= n <= 200)";
                return false;
            }
        }
    } // namespace anonimo: dettagli strumentali al solo prompt

    bool prompt(AlQRParams& p) {
        std::string values[FIELD_COUNT] = {
            std::to_string(p.n), std::to_string(p.d)
        };
        GnFormRunSpec spec{};
        spec.layout_options.header_rows = 2;
        spec.layout_options.top_separator = true;
        spec.layout_options.bottom_separator = true;
        spec.layout_options.hint_line = true;
        spec.layout_options.echo_line = true;
        spec.layout_options.status_rows = 1;
        spec.layout_options.min_viewport_rows = 10;
        spec.layout_options.min_viewport_columns = 80;
        spec.values = values;
        spec.field_count = FIELD_COUNT;
        spec.prepare = prepare;
        spec.render = render;
        spec.change = change;
        spec.help = help;
        spec.validate = validate;
        const auto result = gn_form_run_session(spec);
        if (result != GN_FORM_RUN_ACCEPT) {
            if (result == GN_FORM_RUN_ERROR)
                std::cerr << "Impossibile aprire il form QR/LS.\n";
            return false;
        }
        // Commit atomico: ESC lascia invariata la struct.
        p.n = std::stoi(values[0]);
        p.d = std::stoi(values[1]);
        return true;
    }
} // namespace al_qr_form

namespace fcn_three_form {
    constexpr std::size_t COUNT = 3;

    struct Field {
        const char* label;
        const char* hint;
        double lower;
        double upper;
    };

    struct Config {
        const char* title;
        const char* subtitle;
        const char* description;
        const char* explanation;
        std::array<Field, COUNT> fields;
        bool require_second_ge_first = false;
    };

    void mask(const GnFormContext& c, void* data) {
        const auto& cfg = *static_cast<Config*>(data);
        const auto& l = c.layout;
        const int w = std::max(1, l.terminal_columns - 1);
        gn_screen_clear();
        gn_screen_cursor_visible(0);
        fcn_form::write(l.header_top, 1, cfg.title, w, GN_SCREEN_TITLE);
        fcn_form::write(l.header_top + 1, 3, cfg.subtitle, w - 3);
        fcn_form::separator(l.top_separator_row, l.terminal_columns);
        fcn_form::write(l.viewport.top, 3, cfg.description, w - 3);
        fcn_form::separator(l.bottom_separator_row, l.terminal_columns);
        fcn_form::separator(l.status_separator_row, l.terminal_columns);
    }

    bool prepare(GnFormContext& c, void* data) {
        if (!data || !c.fields || !c.values || c.field_count != COUNT)
            return false;
        const auto& cfg = *static_cast<Config*>(data);
        const int first_col = std::min(
            59, std::max(45, c.layout.terminal_columns - 23));
        const int row = c.layout.viewport.top + 3;
        constexpr int width = 12;
        for (std::size_t i = 0; i < COUNT; ++i) {
            c.fields[i] = GnEntrySpec{
                row + static_cast<int>(2 * i), first_col,
                GN_FIELD_BOUNDED_DECIMAL, width,
                cfg.fields[i].lower, cfg.fields[i].upper,
                1, c.layout.echo_row
            };
        }
        return true;
    }

    void render(const GnFormContext& c, void* data) {
        if (!data || !c.fields || !c.values ||
            c.field_count != COUNT || c.lab >= COUNT) return;
        const auto& cfg = *static_cast<Config*>(data);
        mask(c, data);
        for (std::size_t i = 0; i < COUNT; ++i) {
            const auto& f = c.fields[i];
            fcn_form::write(f.row, 5,
                std::string(i == c.lab ? "> " : "  ") + cfg.fields[i].label,
                f.column - 6);
            fcn_form::write(f.row, f.column,
                fcn_form::field_value(c.values[i], f.length),
                static_cast<int>(f.length), GN_SCREEN_FIELD);
        }
        gn_screen_clear_line(c.layout.echo_row);
        const int w = std::max(1, c.layout.terminal_columns - 1);
        fcn_form::write(c.layout.hint_row, 2, cfg.fields[c.lab].hint,
                        w - 2, GN_SCREEN_MESSAGE);
        fcn_form::write(c.layout.status_top, 2,
                        "ESC Menu    F1 Help    F10 Esegui",
                        w - 2, GN_SCREEN_STATUS);
        if (!c.message.empty())
            fcn_form::write(c.layout.echo_row, 2, c.message,
                            w - 2, GN_SCREEN_ERROR);
        gn_screen_flush();
    }

    GnFormChangeResult change(GnEntryCommand cmd,
                               GnFormContext& c, void*) {
        return fcn_form::change_linear(cmd, c);
    }

    void help(const GnFormContext& c, void* data) {
        const auto& cfg = *static_cast<Config*>(data);
        std::vector<std::string> lines{
            std::string("F1 HELP - ") + cfg.title,
            "", cfg.explanation, "", "Parametri:"
        };
        for (const auto& f : cfg.fields)
            lines.emplace_back(std::string("  ") + f.hint);
        lines.emplace_back("");
        lines.emplace_back("F10 esegue; ESC ritorna al menu.");
        lines.emplace_back("F1 / ENTER / ESC: ritorno ai parametri.");

        gn_screen_clear();
        gn_screen_cursor_visible(0);
        const int w = std::max(1, c.layout.terminal_columns - 1);
        int row = 1;
        for (const auto& s : lines) {
            if (row > c.layout.terminal_rows) break;
            fcn_form::write(row, 2, s, w - 2,
                            row == 1 ? GN_SCREEN_TITLE : GN_SCREEN_NORMAL);
            ++row;
        }
        gn_screen_flush();
        for (;;) {
            GnKeyEvent event{};
            const GnPollResult r = gn_pump_once(&event);
            if (r == GN_POLL_EMPTY) {
                gn_cooperative_pause();
                continue;
            }
            if (r == GN_POLL_ERROR || event.code == GN_KEY_F1 ||
                event.code == GN_KEY_ENTER || event.code == GN_KEY_ESCAPE)
                return;
            gn_screen_beep();
        }
    }

    bool validate(GnFormContext& c, void* data) {
        const auto& cfg = *static_cast<Config*>(data);
        for (std::size_t i = 0; i < COUNT; ++i) {
            if (c.values[i].empty()) {
                c.lab = i;
                c.message = "Campo obbligatorio";
                return false;
            }
        }
        if (cfg.require_second_ge_first) {
            try {
                if (std::stod(c.values[1]) < std::stod(c.values[0])) {
                    c.lab = 1;
                    c.message = "Il finale deve essere >= all'inizio";
                    return false;
                }
            } catch (const std::exception&) {
                c.message = "Valore numerico non valido";
                return false;
            }
        }
        return true;
    }

    bool run(Config& cfg, std::array<double, COUNT>& p) {
        std::string values[COUNT];
        for (std::size_t i = 0; i < COUNT; ++i) {
            std::ostringstream out;
            out << std::setprecision(10) << p[i];
            values[i] = out.str();
        }
        GnFormRunSpec spec{};
        spec.layout_options.header_rows = 2;
        spec.layout_options.top_separator = true;
        spec.layout_options.bottom_separator = true;
        spec.layout_options.hint_line = true;
        spec.layout_options.echo_line = true;
        spec.layout_options.status_rows = 1;
        spec.layout_options.min_viewport_rows = 12;
        spec.layout_options.min_viewport_columns = 80;
        spec.values = values;
        spec.field_count = COUNT;
        spec.user_data = &cfg;
        spec.prepare = prepare;
        spec.render = render;
        spec.change = change;
        spec.help = help;
        spec.validate = validate;
        const GnFormRunResult r = gn_form_run_session(spec);
        if (r == GN_FORM_RUN_ERROR)
            std::cerr << "Errore nella sessione form.\n";
        if (r != GN_FORM_RUN_ACCEPT) return false;
        // I parametri del chiamante sono aggiornati SOLO dopo F10.
        for (std::size_t i = 0; i < COUNT; ++i)
            p[i] = std::stod(values[i]);
        return true;
    }
} // namespace fcn_three_form

namespace sandbox_form {
    bool prompt(SandboxParams& p) {
        static fcn_three_form::Config cfg{
            " Sandbox - form di prova ",
            "Banco sperimentale generico",
            "Tre parametri indipendenti dall'esperimento JL",
            "Form di servizio per futuri collaudi GNPORT.",
            {{{"Inizio", "Inizio: 0 .. 100", 0.0, 100.0},
              {"Fine", "Fine: inizio .. 1000", 0.0, 1000.0},
              {"Parametro", "Parametro: 0.001 .. 10", 0.001, 10.0}}},
            true
        };
        std::array<double, 3> v{{p.i_ini, p.i_max, p.i_val}};
        if (!fcn_three_form::run(cfg, v)) return false;
        p.i_ini = v[0]; p.i_max = v[1]; p.i_val = v[2];
        return true;
    }
}

namespace JL_distanze_form {
    bool prompt(JLDistanceParams& p) {
        static fcn_three_form::Config cfg{
            " JL - distanza euclidea al quadrato ",
            "Test deterministico preliminare alla proiezione",
            "x=(0,0), y=(dx,dy); traslazione comune (t,t)",
            "Verifica D2(x,y) e l'invarianza per traslazione.",
            {{{"Delta X", "dx: -100 .. 100", -100.0, 100.0},
              {"Delta Y", "dy: -100 .. 100", -100.0, 100.0},
              {"Traslazione", "t: -100 .. 100", -100.0, 100.0}}},
            false
        };
        std::array<double, 3> v{{p.dx, p.dy, p.t}};
        if (!fcn_three_form::run(cfg, v)) return false;
        p.dx = v[0]; p.dy = v[1]; p.t = v[2];
        return true;
    }
}

namespace JL_distanze_dataset_form {
    namespace {

        constexpr std::size_t FIELD_COUNT = 5;

        // UNICA sorgente dei limiti numerici: prepare() li trasferisce
        // agli ENTRY; validate() NON li ricontrolla.
        struct FieldDef {
            const char* label;
            const char* hint;
            int length;
            double lower;
            double upper;
        };

        constexpr FieldDef field_defs[FIELD_COUNT] = {
            {"Numero osservazioni n", "Numero di punti del dataset",             4, 2, 9999},
            {"Dimensione originale d", "Numero di feature per osservazione",    4, 2, 9999},
            {"Dimensione ridotta k",  "Dimensione JL; deve essere minore di d",  4, 1, 9999},
            {"Seed dataset X",       "Seme di genera_cluster(n,d,seed)",        9, 0, 999999999},
            {"Seed proiezione A",    "Seme della matrice gaussiana JL",          9, 0, 999999999}
        };

        void mask(const GnFormContext& ctx, void*) {
            const auto& l = ctx.layout;
            const int width = std::max(1, l.terminal_columns - 1);
            gn_screen_clear();
            gn_screen_cursor_visible(0);
            fcn_form::write(l.header_top, 1,
                " JL - distorsioni del dataset ", width, GN_SCREEN_TITLE);
            fcn_form::write(l.header_top + 1, 3,
                "Due cluster, proiezione JL gaussiana", width - 3);
            fcn_form::separator(l.top_separator_row, l.terminal_columns);
            fcn_form::write(l.viewport.top, 3,
                "X: n x d; A: k x d; Y = X A^T: n x k", width - 3);
            fcn_form::separator(l.bottom_separator_row, l.terminal_columns);
            fcn_form::separator(l.status_separator_row, l.terminal_columns);
        }

        bool prepare(GnFormContext& ctx, void*) {
            if (!ctx.fields || !ctx.values || ctx.field_count != FIELD_COUNT)
                return false;

            const int col = std::min(54,
                std::max(43, ctx.layout.terminal_columns - 18));
            const int right_col = col + 9 - 1;
            const int row = ctx.layout.viewport.top + 2;

            for (std::size_t i = 0; i < FIELD_COUNT; ++i) {
                const FieldDef& def = field_defs[i];
                ctx.fields[i] = GnEntrySpec{
                    row + static_cast<int>(2 * i),
                    right_col - def.length + 1,
                    GN_FIELD_BOUNDED_NATURAL,
                    static_cast<std::size_t>(def.length),
                    def.lower,
                    def.upper,
                    1,
                    ctx.layout.echo_row
                };
            }
            return true;
        }

        void render(const GnFormContext& ctx, void* data) {
            if (!ctx.fields || !ctx.values ||
                ctx.field_count != FIELD_COUNT || ctx.lab >= FIELD_COUNT)
                return;

            mask(ctx, data);
            for (std::size_t i = 0; i < FIELD_COUNT; ++i) {
                const auto& f = ctx.fields[i];
                fcn_form::write(f.row, 5,
                    std::string(i == ctx.lab ? "> " : "  ") + field_defs[i].label,
                    f.column - 6);
                fcn_form::write(f.row, f.column,
                    fcn_form::field_value(ctx.values[i], f.length),
                    static_cast<int>(f.length), GN_SCREEN_FIELD);
            }
            gn_screen_clear_line(ctx.layout.echo_row);
            const int width = std::max(1, ctx.layout.terminal_columns - 1);
            fcn_form::write(ctx.layout.hint_row, 2,
                field_defs[ctx.lab].hint, width - 2, GN_SCREEN_MESSAGE);
            fcn_form::write(ctx.layout.status_top, 2,
                "ESC Menu     F1 Help     F10 Esegui",
                width - 2, GN_SCREEN_STATUS);
            if (!ctx.message.empty())
                fcn_form::write(ctx.layout.echo_row, 2,
                    ctx.message, width - 2, GN_SCREEN_ERROR);
            gn_screen_flush();
        }

        GnFormChangeResult change(GnEntryCommand cmd, GnFormContext& ctx, void*) {
            return fcn_form::change_linear(cmd, ctx);
        }

        void help(const GnFormContext& ctx, void*) {
            std::vector<std::string> lines{
                "F1 HELP - JL: distorsioni delle distanze",
                "",
                "X e' un dataset con n righe (osservazioni), d colonne (feature).",
                "A ha k righe, d colonne. Y = X A^T e' n x k.",
                "Un'unica A e' applicata a tutte le osservazioni.",
                "",
                "Parametri [min .. max]:"
            };
            // Anche l'help ricava i limiti dalla stessa tabella, non li duplica.
            for (const FieldDef& f : field_defs) {
                std::ostringstream s;
                s << " " << f.label << " [" << static_cast<long long>(f.lower)
                << " .. " << static_cast<long long>(f.upper) << "]";
                lines.push_back(s.str());
            }
            lines.emplace_back("Vincolo tra campi: k < d.");
            lines.emplace_back("F10 esegue; ESC torna al menu.");
            lines.emplace_back("F1 / ENTER / ESC: ritorno al form.");

            gn_screen_clear();
            gn_screen_cursor_visible(0);
            const int width = std::max(1, ctx.layout.terminal_columns - 1);
            int row = 1;
            for (const auto& line : lines) {
                if (row > ctx.layout.terminal_rows) break;
                fcn_form::write(row, 2, line, width - 2,
                    row == 1 ? GN_SCREEN_TITLE : GN_SCREEN_NORMAL);
                ++row;
            }
            gn_screen_flush();
            for (;;) {
                GnKeyEvent event{};
                const GnPollResult r = gn_pump_once(&event);
                if (r == GN_POLL_EMPTY) {
                    gn_cooperative_pause();
                    continue;
                }
                if (r == GN_POLL_ERROR ||
                    event.code == GN_KEY_F1 ||
                    event.code == GN_KEY_ENTER ||
                    event.code == GN_KEY_ESCAPE) return;
                gn_screen_beep();
            }
        }

        bool validate(GnFormContext& ctx, void*) {
            // Soltanto validazione DI MERITO, fra due campi.
            // Non ripetiamo i lower/upper delle GnEntrySpec.
            try {
                const int d = std::stoi(ctx.values[1]);
                const int k = std::stoi(ctx.values[2]);
                if (k >= d) {
                    ctx.lab = 2;
                    ctx.message = "La dimensione ridotta k deve essere < d";
                    return false;
                }
            } catch (const std::exception&) {
                // Gestione difensiva: sintassi e range del singolo campo
                // restano responsabilita' dell'ENTRY.
                ctx.lab = 2;
                ctx.message = "Valore numerico non valido";
                return false;
            }
            return true;
        }
    } // namespace anonimo

    bool prompt(JLDistanzeDatasetParams& p) {
        std::string values[FIELD_COUNT] = {
            std::to_string(p.n),
            std::to_string(p.d),
            std::to_string(p.k),
            std::to_string(p.seed),
            std::to_string(p.seed_A)
        };

        GnFormRunSpec spec{};
        spec.layout_options.header_rows = 2;
        spec.layout_options.top_separator = true;
        spec.layout_options.bottom_separator = true;
        spec.layout_options.hint_line = true;
        spec.layout_options.echo_line = true;
        spec.layout_options.status_rows = 1;
        spec.layout_options.min_viewport_rows = 14;
        spec.layout_options.min_viewport_columns = 80;
        spec.values = values;
        spec.field_count = FIELD_COUNT;
        spec.prepare = prepare;
        spec.render = render;
        spec.change = change;
        spec.help = help;
        spec.validate = validate;

        const GnFormRunResult result = gn_form_run_session(spec);
        if (result != GN_FORM_RUN_ACCEPT) {
            if (result == GN_FORM_RUN_ERROR)
                std::cerr << "Impossibile aprire il form JL dataset.\n";
            return false;
        }

        // Commit dei parametri solo dopo F10; ESC lascia p invariato.
        JLDistanzeDatasetParams new_params = p;
        new_params.n = std::stoi(values[0]);
        new_params.d = std::stoi(values[1]);
        new_params.k = std::stoi(values[2]);
        new_params.seed = std::stoi(values[3]);
        new_params.seed_A = std::stoi(values[4]);
        p = new_params;
        return true;
    }
} // namespace JL_distanze_dataset_form

namespace JL_distanze_dataMC_form {
    namespace {

        constexpr std::size_t FIELD_COUNT = 6;

        // UNICA sorgente dei limiti numerici: prepare() li trasferisce
        // agli ENTRY; validate() NON li ricontrolla.
        struct FieldDef {
            const char* label;
            const char* hint;
            int length;
            double lower;
            double upper;
        };

        constexpr FieldDef field_defs[FIELD_COUNT] = {
            {"Numero osservazioni n", "Numero di punti del dataset",             4, 2, 9999},
            {"Dimensione originale d", "Numero di feature per osservazione",    4, 2, 9999},
            {"Dimensione ridotta k",  "Dimensione JL; deve essere minore di d",  4, 1, 9999},
            {"Seed dataset X",       "Seme di genera_cluster vettore X",        9, 0, 999999999},
            {"Seed proiezione A",    "Seme della matrice gaussiana JL",          9, 0, 999999999},
            {"Numero proiezioni T",    "N di proiezioni con matrici diverse",          9, 1, 2000}
        };

        void mask(const GnFormContext& ctx, void*) {
            const auto& l = ctx.layout;
            const int width = std::max(1, l.terminal_columns - 1);
            gn_screen_clear();
            gn_screen_cursor_visible(0);
            fcn_form::write(l.header_top, 1,
                " JL - distorsioni del dataset con piu' matrici", width, GN_SCREEN_TITLE);
            fcn_form::write(l.header_top + 1, 3,
                "Due cluster, multiple proiezioni JL gaussiane", width - 3);
            fcn_form::separator(l.top_separator_row, l.terminal_columns);
            fcn_form::write(l.viewport.top, 3,
                "X: n x d; A: k x d; Y = X A^T: n x k", width - 3);
            fcn_form::separator(l.bottom_separator_row, l.terminal_columns);
            fcn_form::separator(l.status_separator_row, l.terminal_columns);
        }

        bool prepare(GnFormContext& ctx, void*) {
            if (!ctx.fields || !ctx.values || ctx.field_count != FIELD_COUNT)
                return false;

            const int col = std::min(54,
                std::max(43, ctx.layout.terminal_columns - 18));
            const int right_col = col + 9 - 1;
            const int row = ctx.layout.viewport.top + 2;

            for (std::size_t i = 0; i < FIELD_COUNT; ++i) {
                const FieldDef& def = field_defs[i];
                ctx.fields[i] = GnEntrySpec{
                    row + static_cast<int>(2 * i),
                    right_col - def.length + 1,
                    GN_FIELD_BOUNDED_NATURAL,
                    static_cast<std::size_t>(def.length),
                    def.lower,
                    def.upper,
                    1,
                    ctx.layout.echo_row
                };
            }
            return true;
        }

        void render(const GnFormContext& ctx, void* data) {
            if (!ctx.fields || !ctx.values ||
                ctx.field_count != FIELD_COUNT || ctx.lab >= FIELD_COUNT)
                return;

            mask(ctx, data);
            for (std::size_t i = 0; i < FIELD_COUNT; ++i) {
                const auto& f = ctx.fields[i];
                fcn_form::write(f.row, 5,
                    std::string(i == ctx.lab ? "> " : "  ") + field_defs[i].label,
                    f.column - 6);
                fcn_form::write(f.row, f.column,
                    fcn_form::field_value(ctx.values[i], f.length),
                    static_cast<int>(f.length), GN_SCREEN_FIELD);
            }
            gn_screen_clear_line(ctx.layout.echo_row);
            const int width = std::max(1, ctx.layout.terminal_columns - 1);
            fcn_form::write(ctx.layout.hint_row, 2,
                field_defs[ctx.lab].hint, width - 2, GN_SCREEN_MESSAGE);
            fcn_form::write(ctx.layout.status_top, 2,
                "ESC Menu     F1 Help     F10 Esegui",
                width - 2, GN_SCREEN_STATUS);
            if (!ctx.message.empty())
                fcn_form::write(ctx.layout.echo_row, 2,
                    ctx.message, width - 2, GN_SCREEN_ERROR);
            gn_screen_flush();
        }

        GnFormChangeResult change(GnEntryCommand cmd, GnFormContext& ctx, void*) {
            return fcn_form::change_linear(cmd, ctx);
        }


        void help(const GnFormContext& ctx, void*) {
            std::vector<std::string> lines{
                "F1 HELP - JL: esperimento Monte Carlo",
                "",
                "X e' un dataset con n osservazioni e d feature.",
                "X viene generato UNA SOLA VOLTA.",
                "Si generano T matrici gaussiane A di dimensione k x d.",
                "Ogni matrice produce Y = X A^T.",
                "",
                "Si misurano le distorsioni delle coppie di punti.",
                "Una proiezione fallisce per epsilon se almeno",
                "una coppia supera la soglia.",
                "",
                "Seed_A iniziale: i trial usano seed consecutivi.",
                "",
                "Parametri [min .. max]:"
            };
            // Anche l'help ricava i limiti dalla stessa tabella, non li duplica.
            for (const FieldDef& f : field_defs) {
                std::ostringstream s;
                s << " " << f.label << " [" << static_cast<long long>(f.lower)
                << " .. " << static_cast<long long>(f.upper) << "]";
                lines.push_back(s.str());
            }
            lines.emplace_back("Vincolo tra campi: k < d.");
            lines.emplace_back("F10 esegue; ESC torna al menu.");
            lines.emplace_back("F1 / ENTER / ESC: ritorno al form.");

            gn_screen_clear();
            gn_screen_cursor_visible(0);
            const int width = std::max(1, ctx.layout.terminal_columns - 1);
            int row = 1;
            for (const auto& line : lines) {
                if (row > ctx.layout.terminal_rows) break;
                fcn_form::write(row, 2, line, width - 2,
                    row == 1 ? GN_SCREEN_TITLE : GN_SCREEN_NORMAL);
                ++row;
            }
            gn_screen_flush();
            for (;;) {
                GnKeyEvent event{};
                const GnPollResult r = gn_pump_once(&event);
                if (r == GN_POLL_EMPTY) {
                    gn_cooperative_pause();
                    continue;
                }
                if (r == GN_POLL_ERROR ||
                    event.code == GN_KEY_F1 ||
                    event.code == GN_KEY_ENTER ||
                    event.code == GN_KEY_ESCAPE) return;
                gn_screen_beep();
            }
        }

        bool validate(GnFormContext& ctx, void*) {
            // Soltanto validazione DI MERITO, fra due campi.
            // Non ripetiamo i lower/upper delle GnEntrySpec.
            try {
                const int d = std::stoi(ctx.values[1]);
                const int k = std::stoi(ctx.values[2]);
                if (k >= d) {
                    ctx.lab = 2;
                    ctx.message = "La dimensione ridotta k deve essere < d";
                    return false;
                }
            } catch (const std::exception&) {
                // Gestione difensiva: sintassi e range del singolo campo
                // restano responsabilita' dell'ENTRY.
                ctx.lab = 2;
                ctx.message = "Valore numerico non valido";
                return false;
            }
            return true;
        }
    } // namespace anonimo


    bool prompt(JLDistanzeMCParams& p) {
        std::string values[FIELD_COUNT] = {
            std::to_string(p.n),
            std::to_string(p.d),
            std::to_string(p.k),
            std::to_string(p.seed),
            std::to_string(p.seed_A),
            std::to_string(p.T)
        };

        GnFormRunSpec spec{};
        spec.layout_options.header_rows = 2;
        spec.layout_options.top_separator = true;
        spec.layout_options.bottom_separator = true;
        spec.layout_options.hint_line = true;
        spec.layout_options.echo_line = true;
        spec.layout_options.status_rows = 1;
        spec.layout_options.min_viewport_rows = 14;
        spec.layout_options.min_viewport_columns = 80;

        spec.values = values;
        spec.field_count = FIELD_COUNT;
        spec.prepare = prepare;
        spec.render = render;
        spec.change = change;
        spec.help = help;
        spec.validate = validate;

        const GnFormRunResult result = gn_form_run_session(spec);

        if (result != GN_FORM_RUN_ACCEPT) {
            if (result == GN_FORM_RUN_ERROR)
                std::cerr
                    << "Impossibile aprire il form JL Monte Carlo.\n";
            return false;
        }

        // Commit atomico solo dopo F10.
        JLDistanzeMCParams new_params = p;

        new_params.n      = std::stoi(values[0]);
        new_params.d      = std::stoi(values[1]);
        new_params.k      = std::stoi(values[2]);
        new_params.seed   = std::stoi(values[3]);
        new_params.seed_A = std::stoi(values[4]);
        new_params.T      = std::stoi(values[5]);

        p = new_params;
        return true;
    }
} // namespace JL_distanze_dataMC_form

// Da aggiungere a fcn_lib_form.cpp (NON compilare questo .inc da solo).
// Richiede JLCoeffParams / namespace prompt dichiarati in fcn_lib_form.h.
// Si affida agli include GNPORT e fcn_form gia' presenti nel .cpp.
namespace JL_stima_coeff_n_form {
    namespace {
        constexpr std::size_t FIELD_COUNT = 15;

        struct FieldDef {
            int poslab;             // label logica della posizione, NON indice
            const char* label;      // etichetta breve, sulla riga del valore
            const char* hint;       // spiegazione completa del campo attivo
            int length;
            double lower;
            double upper;
        };

        // Unica sorgente dei limiti numerici: prepare() li passa a ENTRY.
        constexpr FieldDef field_defs[FIELD_COUNT] = {
            {10, "n min",    "Minimo numero di osservazioni",                  4, 2, 9999},
            {11, "n max",    "Massimo numero di osservazioni",                 4, 2, 9999},
            {12, "Passo/x",  "Passo n lineare o fattore n geometrico",         4, 1, 9999},
            {13, "Modo",     "1 = progressione lineare; 2 = geometrica",       1, 1, 2},
            {20, "eps min",  "Soglia epsilon minima in percentuale",           2, 1, 99},
            {21, "eps max",  "Soglia epsilon massima in percentuale",          2, 1, 99},
            {22, "Passo",    "Passo epsilon in punti percentuali",             2, 1, 99},
            {30, "d",        "Dimensione originale, fissata per la campagna",  4, 2, 9999},
            {31, "Seed X",   "Seme per la generazione dei dataset",            9, 0, 999999999},
            {32, "Seed A",   "Seme iniziale delle matrici JL",                 9, 0, 999999999},
            {33, "T",        "Numero di proiezioni per ogni k",                4, 1, 2000},
            {40, "Succ.%",   "Frequenza percentuale richiesta per il successo", 3, 1, 100},
            {41, "Gaussiana", "Gaussiana: 1=Si, 0=No",                        1, 0, 1},
            {42, "Rademacher", "Rademacher: 1=Si, 0=No",                     1, 0, 1},
            {43, "Sparse s", "Sparse: 0..99 (0=No, 1=Rademacher, 3=Achlioptas)", 2, 0, 99}
        };

        constexpr int cell_col[4] = {3, 22, 41, 60};
        constexpr int cell_right[4] = {19, 38, 57, 76};

        int field_row(const GnFormContext& ctx, int poslab) {
            return ctx.layout.viewport.top + 2 + 3 * (poslab / 10 - 1);
        }

        void mask(const GnFormContext& ctx, void*) {
            const auto& l = ctx.layout;
            const int width = std::max(1, l.terminal_columns - 1);
            gn_screen_clear();
            gn_screen_cursor_visible(0);
            fcn_form::write(l.header_top, 1,
                " JL - stima sperimentale coefficiente C ", width, GN_SCREEN_TITLE);
            fcn_form::write(l.header_top + 1, 3,
                "Ricerca k per n ed epsilon, a probabilita' obiettivo", width - 3);
            fcn_form::separator(l.top_separator_row, l.terminal_columns);
            fcn_form::write(l.viewport.top, 3,
                "Progressioni di n ed epsilon; k e' cercato internamente", width - 3);

            const int top = l.viewport.top;
            fcn_form::write(top + 1, 3, "OSSERVAZIONI n (modo 1: +passo; 2: x fattore)", width - 3);
            fcn_form::write(top + 4, 3, "SOGLIE epsilon (valori percentuali: 20 = 0.20)", width - 3);
            fcn_form::write(top + 7, 3, "DATASET E MONTE CARLO (dimensione, semi, T)", width - 3);
            fcn_form::write(top + 10, 3, "SOGLIA DI SUCCESSO E SCELTA DELLE MATRICI", width - 3);
            // Ultime due righe del viewport minimo a 14 righe; larghezza <= 76.
            fcn_form::write(top + 12, 3,
                "Gaussiana/Rademacher: 1=Si, 0=No; Sparse: 0=No, 1=Rademacher, 3=Achlioptas",
                width - 3);
            fcn_form::write(top + 13, 3,
                "Sparse (s>=1): P(Aij=0)=1-1/s; P(Aij=+sqrt(s/k))=P(Aij=-sqrt(s/k))=1/(2s)",
                width - 3);

            fcn_form::separator(l.bottom_separator_row, l.terminal_columns);
            fcn_form::separator(l.status_separator_row, l.terminal_columns);
        }

        bool prepare(GnFormContext& ctx, void*) {
            if (!ctx.fields || !ctx.values || ctx.field_count != FIELD_COUNT)
                return false;
            for (std::size_t i = 0; i < FIELD_COUNT; ++i) {
                const FieldDef& def = field_defs[i];
                const int slot = def.poslab % 10;
                ctx.fields[i] = GnEntrySpec{
                    field_row(ctx, def.poslab),
                    cell_right[slot] - def.length + 1,
                    GN_FIELD_BOUNDED_NATURAL,
                    static_cast<std::size_t>(def.length),
                    def.lower,
                    def.upper,
                    1,
                    ctx.layout.echo_row
                };
            }
            return true;
        }

        void render(const GnFormContext& ctx, void* data) {
            if (!ctx.fields || !ctx.values ||
                ctx.field_count != FIELD_COUNT || ctx.lab >= FIELD_COUNT)
                return;
            mask(ctx, data);
            for (std::size_t i = 0; i < FIELD_COUNT; ++i) {
                const auto& f = ctx.fields[i];
                const int left = cell_col[field_defs[i].poslab % 10];
                const int width = f.column - left - 1;
                fcn_form::write(f.row, left,
                    std::string(i == ctx.lab ? "> " : "  ") + field_defs[i].label,
                    width);
                fcn_form::write(f.row, f.column,
                    fcn_form::field_value(ctx.values[i], f.length),
                    static_cast<int>(f.length), GN_SCREEN_FIELD);
            }
            gn_screen_clear_line(ctx.layout.echo_row);
            const int width = std::max(1, ctx.layout.terminal_columns - 1);
            fcn_form::write(ctx.layout.hint_row, 2,
                field_defs[ctx.lab].hint, width - 2, GN_SCREEN_MESSAGE);
            fcn_form::write(ctx.layout.status_top, 2,
                "ESC Menu  F1 Help  HOME/END Form  CTRL+frecce Bordi  F10 Esegui",
                width - 2, GN_SCREEN_STATUS);
            if (!ctx.message.empty())
                fcn_form::write(ctx.layout.echo_row, 2,
                    ctx.message, width - 2, GN_SCREEN_ERROR);
            gn_screen_flush();
        }

        // La rotta bidimensionale usa poslab per la geometria e ctx.lab
        // esclusivamente come indice negli array del runner GNPORT.
        GnFormChangeResult move_grid(GnEntryCommand cmd, GnFormContext& ctx) {
            const int pos = field_defs[ctx.lab].poslab;
            const int row = pos / 10;
            const int col = pos % 10;
            std::size_t next = ctx.lab;
            int best_primary = std::numeric_limits<int>::max();
            int best_secondary = std::numeric_limits<int>::max();

            for (std::size_t i = 0; i < FIELD_COUNT; ++i) {
                const int p = field_defs[i].poslab;
                const int r = p / 10;
                const int c = p % 10;
                int primary = 0, secondary = 0;
                bool eligible = true;

                switch (cmd) {
                    case GN_ENTRY_LEFT:
                        eligible = (r == row && c < col); primary = col - c; break;
                    case GN_ENTRY_RIGHT:
                        eligible = (r == row && c > col); primary = c - col; break;
                    case GN_ENTRY_UP:
                        eligible = (r < row && c == col); primary = row - r; break;
                    case GN_ENTRY_DOWN:
                        eligible = (r > row && c == col); primary = r - row; break;
                    case GN_ENTRY_CTRL_LEFT:
                        eligible = (r == row); primary = c; break;
                    case GN_ENTRY_CTRL_RIGHT:
                        eligible = (r == row); primary = -c; break;
                    case GN_ENTRY_CTRL_UP:
                        eligible = (c == col); primary = r; break;
                    case GN_ENTRY_CTRL_DOWN:
                        eligible = (c == col); primary = -r; break;
                    case GN_ENTRY_HOME:
                        primary = p; break;
                    case GN_ENTRY_END:
                        primary = -p; break;
                    default:
                        eligible = false; break;
                }
                if (eligible && (primary < best_primary ||
                                 (primary == best_primary && secondary < best_secondary))) {
                    best_primary = primary;
                    best_secondary = secondary;
                    next = i;
                }
            }
            if (next == ctx.lab) gn_screen_beep();
            else ctx.lab = next;
            return GN_FORM_CHANGE_CONTINUE;
        }

        GnFormChangeResult change(GnEntryCommand cmd, GnFormContext& ctx, void*) {
            switch (cmd) {
                case GN_ENTRY_LEFT: case GN_ENTRY_RIGHT:
                case GN_ENTRY_UP: case GN_ENTRY_DOWN:
                case GN_ENTRY_CTRL_LEFT: case GN_ENTRY_CTRL_RIGHT:
                case GN_ENTRY_CTRL_UP: case GN_ENTRY_CTRL_DOWN:
                case GN_ENTRY_HOME: case GN_ENTRY_END:
                    return move_grid(cmd, ctx);
                case GN_ENTRY_PAGE_UP: case GN_ENTRY_PAGE_DOWN:
                case GN_ENTRY_CTRL_PAGE_UP: case GN_ENTRY_CTRL_PAGE_DOWN:
                    // Form monopagina: paging rinviato, nessuna falsa rotta lineare.
                    gn_screen_beep();
                    return GN_FORM_CHANGE_CONTINUE;
                default:
                    return fcn_form::change_linear(cmd, ctx);
            }
        }

        void help(const GnFormContext& ctx, void*) {
            std::vector<std::string> lines {
                "F1 - JL: stima C95 al variare di n",
                "n: modo 1=+passo, modo 2=x fattore; eps e Succ.% in %.",
                "Gaussiana: 1=Si, 0=No; Rademacher: 1=Si, 0=No.",
                "Sparse s: 0=No; 1=Rademacher; 3=Achlioptas (max 99).",
                "Sparse: P(Aij=0)=1-1/s; P(Aij=+sqrt(s/k))=P(Aij=-sqrt(s/k))=1/(2s).",
                "Successo: TUTTE le coppie rispettano eps; soglia Succ.% su T.",
                "HOME/END = estremi form; CTRL+frecce = bordi; F10 = esegui.",
                "Parametri [min .. max]:"
            };
            for (const auto& f : field_defs) {
                std::ostringstream s;
                s << f.label << " [" << static_cast<long long>(f.lower)
                  << " .. " << static_cast<long long>(f.upper) << "]";
                lines.push_back(s.str());
            }
            lines.emplace_back("F10 esegue, ESC annulla. F1/ENTER/ESC chiude l'help.");
            gn_screen_clear();
            gn_screen_cursor_visible(0);
            const int width = std::max(1, ctx.layout.terminal_columns - 1);
            int row = 1;
            for (const auto& line : lines) {
                if (row > ctx.layout.terminal_rows) break;
                fcn_form::write(row, 2, line, width - 2,
                    row == 1 ? GN_SCREEN_TITLE : GN_SCREEN_NORMAL);
                ++row;
            }
            gn_screen_flush();
            for (;;) {
                GnKeyEvent event{};
                const GnPollResult r = gn_pump_once(&event);
                if (r == GN_POLL_EMPTY) {
                    gn_cooperative_pause();
                    continue;
                }
                if (r == GN_POLL_ERROR || event.code == GN_KEY_F1 ||
                    event.code == GN_KEY_ENTER || event.code == GN_KEY_ESCAPE)
                    return;
                gn_screen_beep();
            }
        }

        bool validate(GnFormContext& ctx, void*) {
            // Solo vincoli fra campi: i singoli range sono autoritativi in ENTRY.
            try {
                const int n_min = std::stoi(ctx.values[0]);
                const int n_max = std::stoi(ctx.values[1]);
                const int n_step = std::stoi(ctx.values[2]);
                const int n_mode = std::stoi(ctx.values[3]);
                const int eps_min = std::stoi(ctx.values[4]);
                const int eps_max = std::stoi(ctx.values[5]);
                if (n_min > n_max) {
                    ctx.lab = 1;
                    ctx.message = "n massimo deve essere >= n minimo";
                    return false;
                }
                if (n_mode == 2 && n_step < 2) {
                    ctx.lab = 2;
                    ctx.message = "Progressione geometrica: fattore >= 2";
                    return false;
                }
                if (eps_min > eps_max) {
                    ctx.lab = 5;
                    ctx.message = "epsilon massimo deve essere >= epsilon minimo";
                    return false;
                }
                // Vincolo di merito tra i tre campi; i loro bounds sono in ENTRY.
                if (std::stoi(ctx.values[12]) == 0 &&
                    std::stoi(ctx.values[13]) == 0 &&
                    std::stoi(ctx.values[14]) == 0) {
                    ctx.lab = 12;
                    ctx.message = "Selezionare almeno una matrice A";
                    return false;
                }
            } catch (const std::exception&) {
                // Difesa sui dati non interpretabili, non sostituisce ENTRY.
                ctx.message = "Valore numerico non interpretabile";
                return false;
            }
            return true;
        }
    } // namespace anonimo

    bool prompt(JLCoeffNParams& p) {
        std::string values[FIELD_COUNT] = {
            std::to_string(p.n_min), std::to_string(p.n_max),
            std::to_string(p.n_step), std::to_string(p.n_mode),
            std::to_string(p.eps_min_pct), std::to_string(p.eps_max_pct),
            std::to_string(p.eps_step_pct), std::to_string(p.d),
            std::to_string(p.seed_X), std::to_string(p.seed_A),
            std::to_string(p.T), std::to_string(p.success_pct),
            std::to_string(p.gaussian), std::to_string(p.rademacher),
            std::to_string(p.sparse_s)
        };
        GnFormRunSpec spec{};
        spec.layout_options.header_rows = 2;
        spec.layout_options.top_separator = true;
        spec.layout_options.bottom_separator = true;
        spec.layout_options.hint_line = true;
        spec.layout_options.echo_line = true;
        spec.layout_options.status_rows = 1;
        spec.layout_options.min_viewport_rows = 14;
        spec.layout_options.min_viewport_columns = 80;
        spec.values = values;
        spec.field_count = FIELD_COUNT;
        spec.prepare = prepare;
        spec.render = render;
        spec.change = change;
        spec.help = help;
        spec.validate = validate;

        const GnFormRunResult result = gn_form_run_session(spec);
        if (result != GN_FORM_RUN_ACCEPT) {
            if (result == GN_FORM_RUN_ERROR)
                std::cerr << "Impossibile aprire il form JL coefficiente.\n";
            return false;
        }
        JLCoeffNParams updated = p;
        updated.n_min = std::stoi(values[0]);
        updated.n_max = std::stoi(values[1]);
        updated.n_step = std::stoi(values[2]);
        updated.n_mode = std::stoi(values[3]);
        updated.eps_min_pct = std::stoi(values[4]);
        updated.eps_max_pct = std::stoi(values[5]);
        updated.eps_step_pct = std::stoi(values[6]);
        updated.d = std::stoi(values[7]);
        updated.seed_X = std::stoi(values[8]);
        updated.seed_A = std::stoi(values[9]);
        updated.T = std::stoi(values[10]);
        updated.success_pct = std::stoi(values[11]);
        updated.gaussian = std::stoi(values[12]);
        updated.rademacher = std::stoi(values[13]);
        updated.sparse_s = std::stoi(values[14]);
        p = updated;  // Commit soltanto dopo F10.
        return true;
    }
} // namespace JL_stima_coeff_n_form

namespace JL_stima_coeff_d_form {
    namespace {
        constexpr std::size_t FIELD_COUNT = 15;

        struct FieldDef {
            int poslab;             // label logica della posizione, NON indice
            const char* label;      // etichetta breve, sulla riga del valore
            const char* hint;       // spiegazione completa del campo attivo
            int length;
            double lower;
            double upper;
        };

        // Unica sorgente dei limiti numerici: prepare() li passa a ENTRY.
        constexpr FieldDef field_defs[FIELD_COUNT] = {
            {10, "d min",    "Dimensione originale minima",                  4, 2, 9999},
            {11, "d max",    "Dimensione originale massima",                 4, 2, 9999},
            {12, "Passo/x",  "Passo d lineare o fattore d geometrico",         4, 1, 9999},
            {13, "Modo",     "1 = progressione lineare; 2 = geometrica",       1, 1, 2},
            {20, "eps min",  "Soglia epsilon minima in percentuale",           2, 1, 99},
            {21, "eps max",  "Soglia epsilon massima in percentuale",          2, 1, 99},
            {22, "Passo",    "Passo epsilon in punti percentuali",             2, 1, 99},
            {30, "n",        "Numero di osservazioni, fisso per la campagna",  4, 2, 9999},
            {31, "Seed X",   "Seme per la generazione dei dataset",            9, 0, 999999999},
            {32, "Seed A",   "Seme iniziale delle matrici JL",                 9, 0, 999999999},
            {33, "T",        "Numero di proiezioni per ogni k",                4, 1, 2000},
            {40, "Succ.%",   "Frequenza percentuale richiesta per il successo", 3, 1, 100},
            {41, "Gaussiana", "Gaussiana: 1=Si, 0=No",                        1, 0, 1},
            {42, "Rademacher", "Rademacher: 1=Si, 0=No",                     1, 0, 1},
            {43, "Sparse s", "Sparse: 0..99 (0=No, 1=Rademacher, 3=Achlioptas)", 2, 0, 99}
        };

        constexpr int cell_col[4] = {3, 22, 41, 60};
        constexpr int cell_right[4] = {19, 38, 57, 76};

        int field_row(const GnFormContext& ctx, int poslab) {
            return ctx.layout.viewport.top + 2 + 3 * (poslab / 10 - 1);
        }

        void mask(const GnFormContext& ctx, void*) {
            const auto& l = ctx.layout;
            const int width = std::max(1, l.terminal_columns - 1);
            gn_screen_clear();
            gn_screen_cursor_visible(0);
            fcn_form::write(l.header_top, 1,
                " JL - stima sperimentale coefficiente C ", width, GN_SCREEN_TITLE);
            fcn_form::write(l.header_top + 1, 3,
                "Ricerca k al variare di d, con n fisso", width - 3);
            fcn_form::separator(l.top_separator_row, l.terminal_columns);
            fcn_form::write(l.viewport.top, 3,
                "Progressioni di d ed epsilon; n fisso, k cercato internamente", width - 3);

            const int top = l.viewport.top;
            fcn_form::write(top + 1, 3, "DIMENSIONE d (modo 1: +passo; 2: x fattore)", width - 3);
            fcn_form::write(top + 4, 3, "SOGLIE epsilon (valori percentuali: 20 = 0.20)", width - 3);
            fcn_form::write(top + 7, 3, "DATASET E MONTE CARLO (dimensione, semi, T)", width - 3);
            fcn_form::write(top + 10, 3, "SOGLIA DI SUCCESSO E SCELTA DELLE MATRICI", width - 3);
            // Ultime due righe del viewport minimo a 14 righe; larghezza <= 76.
            fcn_form::write(top + 12, 3,
                "Gaussiana/Rademacher: 1=Si, 0=No; Sparse: 0=No, 1=Rademacher, 3=Achlioptas",
                width - 3);
            fcn_form::write(top + 13, 3,
                "Sparse (s>=1): P(Aij=0)=1-1/s; P(Aij=+sqrt(s/k))=P(Aij=-sqrt(s/k))=1/(2s)",
                width - 3);

            fcn_form::separator(l.bottom_separator_row, l.terminal_columns);
            fcn_form::separator(l.status_separator_row, l.terminal_columns);
        }

        bool prepare(GnFormContext& ctx, void*) {
            if (!ctx.fields || !ctx.values || ctx.field_count != FIELD_COUNT)
                return false;
            for (std::size_t i = 0; i < FIELD_COUNT; ++i) {
                const FieldDef& def = field_defs[i];
                const int slot = def.poslab % 10;
                ctx.fields[i] = GnEntrySpec{
                    field_row(ctx, def.poslab),
                    cell_right[slot] - def.length + 1,
                    GN_FIELD_BOUNDED_NATURAL,
                    static_cast<std::size_t>(def.length),
                    def.lower,
                    def.upper,
                    1,
                    ctx.layout.echo_row
                };
            }
            return true;
        }

        void render(const GnFormContext& ctx, void* data) {
            if (!ctx.fields || !ctx.values ||
                ctx.field_count != FIELD_COUNT || ctx.lab >= FIELD_COUNT)
                return;
            mask(ctx, data);
            for (std::size_t i = 0; i < FIELD_COUNT; ++i) {
                const auto& f = ctx.fields[i];
                const int left = cell_col[field_defs[i].poslab % 10];
                const int width = f.column - left - 1;
                fcn_form::write(f.row, left,
                    std::string(i == ctx.lab ? "> " : "  ") + field_defs[i].label,
                    width);
                fcn_form::write(f.row, f.column,
                    fcn_form::field_value(ctx.values[i], f.length),
                    static_cast<int>(f.length), GN_SCREEN_FIELD);
            }
            gn_screen_clear_line(ctx.layout.echo_row);
            const int width = std::max(1, ctx.layout.terminal_columns - 1);
            fcn_form::write(ctx.layout.hint_row, 2,
                field_defs[ctx.lab].hint, width - 2, GN_SCREEN_MESSAGE);
            fcn_form::write(ctx.layout.status_top, 2,
                "ESC Menu  F1 Help  HOME/END Form  CTRL+frecce Bordi  F10 Esegui",
                width - 2, GN_SCREEN_STATUS);
            if (!ctx.message.empty())
                fcn_form::write(ctx.layout.echo_row, 2,
                    ctx.message, width - 2, GN_SCREEN_ERROR);
            gn_screen_flush();
        }

        // La rotta bidimensionale usa poslab per la geometria e ctx.lab
        // esclusivamente come indice negli array del runner GNPORT.
        GnFormChangeResult move_grid(GnEntryCommand cmd, GnFormContext& ctx) {
            const int pos = field_defs[ctx.lab].poslab;
            const int row = pos / 10;
            const int col = pos % 10;
            std::size_t next = ctx.lab;
            int best_primary = std::numeric_limits<int>::max();
            int best_secondary = std::numeric_limits<int>::max();

            for (std::size_t i = 0; i < FIELD_COUNT; ++i) {
                const int p = field_defs[i].poslab;
                const int r = p / 10;
                const int c = p % 10;
                int primary = 0, secondary = 0;
                bool eligible = true;

                switch (cmd) {
                    case GN_ENTRY_LEFT:
                        eligible = (r == row && c < col); primary = col - c; break;
                    case GN_ENTRY_RIGHT:
                        eligible = (r == row && c > col); primary = c - col; break;
                    case GN_ENTRY_UP:
                        eligible = (r < row && c == col); primary = row - r; break;
                    case GN_ENTRY_DOWN:
                        eligible = (r > row && c == col); primary = r - row; break;
                    case GN_ENTRY_CTRL_LEFT:
                        eligible = (r == row); primary = c; break;
                    case GN_ENTRY_CTRL_RIGHT:
                        eligible = (r == row); primary = -c; break;
                    case GN_ENTRY_CTRL_UP:
                        eligible = (c == col); primary = r; break;
                    case GN_ENTRY_CTRL_DOWN:
                        eligible = (c == col); primary = -r; break;
                    case GN_ENTRY_HOME:
                        primary = p; break;
                    case GN_ENTRY_END:
                        primary = -p; break;
                    default:
                        eligible = false; break;
                }
                if (eligible && (primary < best_primary ||
                                 (primary == best_primary && secondary < best_secondary))) {
                    best_primary = primary;
                    best_secondary = secondary;
                    next = i;
                }
            }
            if (next == ctx.lab) gn_screen_beep();
            else ctx.lab = next;
            return GN_FORM_CHANGE_CONTINUE;
        }

        GnFormChangeResult change(GnEntryCommand cmd, GnFormContext& ctx, void*) {
            switch (cmd) {
                case GN_ENTRY_LEFT: case GN_ENTRY_RIGHT:
                case GN_ENTRY_UP: case GN_ENTRY_DOWN:
                case GN_ENTRY_CTRL_LEFT: case GN_ENTRY_CTRL_RIGHT:
                case GN_ENTRY_CTRL_UP: case GN_ENTRY_CTRL_DOWN:
                case GN_ENTRY_HOME: case GN_ENTRY_END:
                    return move_grid(cmd, ctx);
                case GN_ENTRY_PAGE_UP: case GN_ENTRY_PAGE_DOWN:
                case GN_ENTRY_CTRL_PAGE_UP: case GN_ENTRY_CTRL_PAGE_DOWN:
                    // Form monopagina: paging rinviato, nessuna falsa rotta lineare.
                    gn_screen_beep();
                    return GN_FORM_CHANGE_CONTINUE;
                default:
                    return fcn_form::change_linear(cmd, ctx);
            }
        }

        void help(const GnFormContext& ctx, void*) {
            std::vector<std::string> lines {
                "F1 - JL: stima C95 al variare di d",
                "d: modo 1=+passo, modo 2=x fattore; eps e Succ.% in %.",
                "Gaussiana: 1=Si, 0=No; Rademacher: 1=Si, 0=No.",
                "Sparse s: 0=No; 1=Rademacher; 3=Achlioptas (max 99).",
                "Sparse: P(Aij=0)=1-1/s; P(Aij=+sqrt(s/k))=P(Aij=-sqrt(s/k))=1/(2s).",
                "Successo: TUTTE le coppie rispettano eps; soglia Succ.% su T.",
                "HOME/END = estremi form; CTRL+frecce = bordi; F10 = esegui.",
                "Parametri [min .. max]:"
            };
            for (const auto& f : field_defs) {
                std::ostringstream s;
                s << f.label << " [" << static_cast<long long>(f.lower)
                  << " .. " << static_cast<long long>(f.upper) << "]";
                lines.push_back(s.str());
            }
            lines.emplace_back("F10 esegue, ESC annulla. F1/ENTER/ESC chiude l'help.");
            gn_screen_clear();
            gn_screen_cursor_visible(0);
            const int width = std::max(1, ctx.layout.terminal_columns - 1);
            int row = 1;
            for (const auto& line : lines) {
                if (row > ctx.layout.terminal_rows) break;
                fcn_form::write(row, 2, line, width - 2,
                    row == 1 ? GN_SCREEN_TITLE : GN_SCREEN_NORMAL);
                ++row;
            }
            gn_screen_flush();
            for (;;) {
                GnKeyEvent event{};
                const GnPollResult r = gn_pump_once(&event);
                if (r == GN_POLL_EMPTY) {
                    gn_cooperative_pause();
                    continue;
                }
                if (r == GN_POLL_ERROR || event.code == GN_KEY_F1 ||
                    event.code == GN_KEY_ENTER || event.code == GN_KEY_ESCAPE)
                    return;
                gn_screen_beep();
            }
        }

        bool validate(GnFormContext& ctx, void*) {
            // Solo vincoli fra campi: i singoli range sono autoritativi in ENTRY.
            try {
                const int d_min = std::stoi(ctx.values[0]);
                const int d_max = std::stoi(ctx.values[1]);
                const int d_step = std::stoi(ctx.values[2]);
                const int d_mode = std::stoi(ctx.values[3]);
                const int eps_min = std::stoi(ctx.values[4]);
                const int eps_max = std::stoi(ctx.values[5]);
                if (d_min > d_max) {
                    ctx.lab = 1;
                    ctx.message = "d massimo deve essere >= d minimo";
                    return false;
                }
                if (d_mode == 2 && d_step < 2) {
                    ctx.lab = 2;
                    ctx.message = "Progressione geometrica: fattore >= 2";
                    return false;
                }
                if (eps_min > eps_max) {
                    ctx.lab = 5;
                    ctx.message = "epsilon massimo deve essere >= epsilon minimo";
                    return false;
                }
                // Vincolo di merito tra i tre campi; i loro bounds sono in ENTRY.
                if (std::stoi(ctx.values[12]) == 0 &&
                    std::stoi(ctx.values[13]) == 0 &&
                    std::stoi(ctx.values[14]) == 0) {
                    ctx.lab = 12;
                    ctx.message = "Selezionare almeno una matrice A";
                    return false;
                }
            } catch (const std::exception&) {
                // Difesa sui dati non interpretabili, non sostituisce ENTRY.
                ctx.message = "Valore numerico non interpretabile";
                return false;
            }
            return true;
        }
    } // namespace anonimo

    bool prompt(JLCoeffDParams& p) {
        std::string values[FIELD_COUNT] = {
            std::to_string(p.d_min), std::to_string(p.d_max),
            std::to_string(p.d_step), std::to_string(p.d_mode),
            std::to_string(p.eps_min_pct), std::to_string(p.eps_max_pct),
            std::to_string(p.eps_step_pct), std::to_string(p.n),
            std::to_string(p.seed_X), std::to_string(p.seed_A),
            std::to_string(p.T), std::to_string(p.success_pct),
            std::to_string(p.gaussian), std::to_string(p.rademacher),
            std::to_string(p.sparse_s)
        };
        GnFormRunSpec spec{};
        spec.layout_options.header_rows = 2;
        spec.layout_options.top_separator = true;
        spec.layout_options.bottom_separator = true;
        spec.layout_options.hint_line = true;
        spec.layout_options.echo_line = true;
        spec.layout_options.status_rows = 1;
        spec.layout_options.min_viewport_rows = 14;
        spec.layout_options.min_viewport_columns = 80;
        spec.values = values;
        spec.field_count = FIELD_COUNT;
        spec.prepare = prepare;
        spec.render = render;
        spec.change = change;
        spec.help = help;
        spec.validate = validate;

        const GnFormRunResult result = gn_form_run_session(spec);
        if (result != GN_FORM_RUN_ACCEPT) {
            if (result == GN_FORM_RUN_ERROR)
                std::cerr << "Impossibile aprire il form JL coefficiente.\n";
            return false;
        }
        JLCoeffDParams updated = p;
        updated.d_min = std::stoi(values[0]);
        updated.d_max = std::stoi(values[1]);
        updated.d_step = std::stoi(values[2]);
        updated.d_mode = std::stoi(values[3]);
        updated.eps_min_pct = std::stoi(values[4]);
        updated.eps_max_pct = std::stoi(values[5]);
        updated.eps_step_pct = std::stoi(values[6]);
        updated.n = std::stoi(values[7]);
        updated.seed_X = std::stoi(values[8]);
        updated.seed_A = std::stoi(values[9]);
        updated.T = std::stoi(values[10]);
        updated.success_pct = std::stoi(values[11]);
        updated.gaussian = std::stoi(values[12]);
        updated.rademacher = std::stoi(values[13]);
        updated.sparse_s = std::stoi(values[14]);
        p = updated;  // Commit soltanto dopo F10.
        return true;
    }
} // namespace JL_stima_coeff_d_form

// FCN Lab - due form GNPORT (12-11-2026)
// INCOLLARE in fcn_lib_form.cpp; non compilare questo .inc autonomamente.
// Richiede le struct dichiarate in fcn_lib_form.h e i consueti include GNPORT.
// Range numerici SOLO nelle GnEntrySpec, non replicati nel validate().
// ESC annulla, F10 accetta; HOME/END e frecce seguono poslab.

namespace JL_PCA_K_MC_form {
    namespace {
        constexpr std::size_t FIELD_COUNT=11;
        constexpr const char* HELP_TITLE="JL PCA - Monte Carlo con k variabile - HELP";
        struct FieldDef {
            int poslab;
            const char* label;
            const char* hint;
            int length;
            double lower,upper;
        };
        constexpr FieldDef field_defs[FIELD_COUNT]={
            {10, "k 1", "Prima dimensione proiettata (almeno 6 per lo spettro)", 4, 6, 5000},
            {11, "k 2", "Seconda dimensione, se N k >= 2", 4, 6, 5000},
            {12, "k 3", "Terza dimensione, se N k >= 3", 4, 6, 5000},
            {13, "k 4", "Quarta dimensione, se N k = 4", 4, 6, 5000},
            {20, "N k", "Numero di valori k utilizzati (prime N k caselle)", 1, 1, 4},
            {21, "T", "Numero di matrici gaussiane indipendenti per k", 3, 1, 100},
            {22, "eps %", "Soglia JL in percentuale: 50=0.50", 2, 1, 99},
            {23, "Seed A", "Seed iniziale delle matrici gaussiane annidate", 9, 0, 999999999},
            {30, "n", "Numero punti del dataset (pari, almeno 8)", 4, 8, 1000},
            {31, "d", "Numero feature (almeno 7 per misurare la coda6)", 4, 7, 5000},
            {32, "Seed X", "Seed del dataset; modello Federico invariato", 9, 0, 999999999},
        };
        constexpr int cell_left[4]={3,22,41,60};
        constexpr int cell_right[4]={19,38,57,76};
        int field_row(const GnFormContext& ctx,int poslab) {
            return ctx.layout.viewport.top+2+3*(poslab/10-1);
        }
        void mask(const GnFormContext& ctx,void*) {
            const auto& l=ctx.layout;
            const int width=std::max(1,l.terminal_columns-1);
            gn_screen_clear();gn_screen_cursor_visible(0);
            fcn_form::write(l.header_top,1," JL PCA - Monte Carlo con k variabile ",width,GN_SCREEN_TITLE);
            fcn_form::write(l.header_top+1,3,"Matrici gaussiane annidate; ESC annulla, F10 esegue",width-3);
            fcn_form::separator(l.top_separator_row,l.terminal_columns);
            fcn_form::write(l.viewport.top,3,
                "Dataset Federico: centri U[-1,1]^d; rumore N(0,0.3^2)",width-3);
            const int top=l.viewport.top;
            fcn_form::write(top+1,3,"DIMENSIONI JL - solo le prime N k sono attive",width-3);
            fcn_form::write(top+4,3,"CAMPAGNA - quanti k, repliche, soglia, seed A",width-3);
            fcn_form::write(top+7,3,"DATASET - n, d, seed X",width-3);
            fcn_form::separator(l.bottom_separator_row,l.terminal_columns);
            fcn_form::separator(l.status_separator_row,l.terminal_columns);
        }
        bool prepare(GnFormContext& ctx,void*) {
            if(!ctx.fields || !ctx.values || ctx.field_count!=FIELD_COUNT) return false;
            for(std::size_t i=0;i<FIELD_COUNT;++i) {
                const auto& def=field_defs[i];
                const int slot=def.poslab%10;
                ctx.fields[i]=GnEntrySpec{
                    field_row(ctx,def.poslab),
                    cell_right[slot]-def.length+1,
                    GN_FIELD_BOUNDED_NATURAL,
                    static_cast<std::size_t>(def.length),
                    def.lower,def.upper,1,ctx.layout.echo_row
                };
            }
            return true;
        }
        void render(const GnFormContext& ctx,void* data) {
            if(!ctx.fields || !ctx.values || ctx.field_count!=FIELD_COUNT ||
               ctx.lab>=FIELD_COUNT) return;
            mask(ctx,data);
            for(std::size_t i=0;i<FIELD_COUNT;++i) {
                const auto& f=ctx.fields[i];
                const int left=cell_left[field_defs[i].poslab%10];
                const int width=f.column-left-1;
                fcn_form::write(f.row,left,
                    std::string(i==ctx.lab?"> ":"  ")+field_defs[i].label,width);
                fcn_form::write(f.row,f.column,
                    fcn_form::field_value(ctx.values[i],f.length),
                    static_cast<int>(f.length),GN_SCREEN_FIELD);
            }
            gn_screen_clear_line(ctx.layout.echo_row);
            const int width=std::max(1,ctx.layout.terminal_columns-1);
            fcn_form::write(ctx.layout.hint_row,2,
                field_defs[ctx.lab].hint,width-2,GN_SCREEN_MESSAGE);
            fcn_form::write(ctx.layout.status_top,2,
                "ESC Menu  F1 Help  HOME/END Form  CTRL+frecce Bordi  F10 Esegui",
                width-2,GN_SCREEN_STATUS);
            if(!ctx.message.empty())
                fcn_form::write(ctx.layout.echo_row,2,
                    ctx.message,width-2,GN_SCREEN_ERROR);
            gn_screen_flush();
        }

        GnFormChangeResult move_grid(GnEntryCommand cmd, GnFormContext& ctx) {
            const int pos=field_defs[ctx.lab].poslab;
            const int row=pos/10, col=pos%10;
            std::size_t next=ctx.lab;
            int best_p=std::numeric_limits<int>::max();
            int best_s=std::numeric_limits<int>::max();
            for (std::size_t i=0;i<FIELD_COUNT;++i) {
                const int p=field_defs[i].poslab,r=p/10,c=p%10;
                int primary=0,secondary=0;
                bool eligible=true;
                switch (cmd) {
                    case GN_ENTRY_LEFT:  eligible=r==row && c<col; primary=col-c; break;
                    case GN_ENTRY_RIGHT: eligible=r==row && c>col; primary=c-col; break;
                    case GN_ENTRY_UP:    eligible=r<row; primary=row-r; secondary=std::abs(c-col); break;
                    case GN_ENTRY_DOWN:  eligible=r>row; primary=r-row; secondary=std::abs(c-col); break;
                    case GN_ENTRY_CTRL_LEFT:  eligible=r==row; primary=c; break;
                    case GN_ENTRY_CTRL_RIGHT: eligible=r==row; primary=-c; break;
                    case GN_ENTRY_CTRL_UP:    eligible=c==col; primary=r; break;
                    case GN_ENTRY_CTRL_DOWN:  eligible=c==col; primary=-r; break;
                    case GN_ENTRY_HOME: primary=p; break;
                    case GN_ENTRY_END:  primary=-p; break;
                    default: eligible=false;
                }
                if (eligible && (primary<best_p ||
                    (primary==best_p && secondary<best_s))) {
                    best_p=primary;best_s=secondary;next=i;
                }
            }
            if (next==ctx.lab) gn_screen_beep();
            else ctx.lab=next;
            return GN_FORM_CHANGE_CONTINUE;
        }
        GnFormChangeResult change(GnEntryCommand cmd,GnFormContext& ctx,void*) {
            switch(cmd) {
                case GN_ENTRY_LEFT: case GN_ENTRY_RIGHT:
                case GN_ENTRY_UP: case GN_ENTRY_DOWN:
                case GN_ENTRY_CTRL_LEFT: case GN_ENTRY_CTRL_RIGHT:
                case GN_ENTRY_CTRL_UP: case GN_ENTRY_CTRL_DOWN:
                case GN_ENTRY_HOME: case GN_ENTRY_END:
                    return move_grid(cmd,ctx);
                case GN_ENTRY_PAGE_UP: case GN_ENTRY_PAGE_DOWN:
                case GN_ENTRY_CTRL_PAGE_UP: case GN_ENTRY_CTRL_PAGE_DOWN:
                    gn_screen_beep();
                    return GN_FORM_CHANGE_CONTINUE;
                default: return fcn_form::change_linear(cmd,ctx);
            }
        }
        void help(const GnFormContext& ctx,void*) {
            std::vector<std::string> lines {
                HELP_TITLE,
                "",
                "HOME/END: primo/ultimo campo del form.",
                "CTRL+SX/DX: inizio/fine riga; CTRL+SU/GIU: colonna.",
                "F10 esegue; ESC annulla e torna al menu.",
                "",
                "Limiti ENTRY (min..max):"
            };
            for (const auto& f:field_defs) {
                std::ostringstream s;
                s<<f.label<<" ["<<static_cast<long long>(f.lower)
                 <<".."<<static_cast<long long>(f.upper)<<"]";
                lines.push_back(s.str());
            }
            lines.emplace_back("F1/ENTER/ESC chiude questo aiuto.");
            gn_screen_clear();gn_screen_cursor_visible(0);
            const int width=std::max(1,ctx.layout.terminal_columns-1);
            int row=1;
            for(const auto& l:lines) {
                if (row>ctx.layout.terminal_rows) break;
                fcn_form::write(row,2,l,width-2,
                    row==1? GN_SCREEN_TITLE:GN_SCREEN_NORMAL);
                ++row;
            }
            gn_screen_flush();
            for(;;) {
                GnKeyEvent event{};
                const GnPollResult r=gn_pump_once(&event);
                if(r==GN_POLL_EMPTY){gn_cooperative_pause();continue;}
                if(r==GN_POLL_ERROR || event.code==GN_KEY_F1 ||
                   event.code==GN_KEY_ENTER || event.code==GN_KEY_ESCAPE)
                    return;
                gn_screen_beep();
            }
        }

        bool validate(GnFormContext& ctx,void*) {
            // Solo vincoli TRA campi. I range numerici sono in ENTRY.
            try {
                const int count=std::stoi(ctx.values[4]);
                const int d=std::stoi(ctx.values[9]);
                const int n=std::stoi(ctx.values[8]);
                if(n%2!=0) {
                    ctx.lab=8;
                    ctx.message="n deve essere pari (due cluster bilanciati)";
                    return false;
                }
                for(int i=0;i<count;++i) {
                    if(std::stoi(ctx.values[i])>d) {
                        ctx.lab=static_cast<std::size_t>(i);
                        ctx.message="Ogni k attivo deve essere <= d";
                        return false;
                    }
                }
                for(int i=1;i<count;++i) {
                    if(std::stoi(ctx.values[i]) <= std::stoi(ctx.values[i-1])) {
                        ctx.lab=static_cast<std::size_t>(i);
                        ctx.message="I k attivi devono essere strettamente crescenti";
                        return false;
                    }
                }
            } catch(const std::exception&) {
                ctx.message="Valore non interpretabile";
                return false;
            }
            return true;
        }
    } // namespace interno
    bool prompt(JLPCAKMCParams& p) {
        std::string values[FIELD_COUNT]={
            std::to_string(p.k1), std::to_string(p.k2), std::to_string(p.k3), std::to_string(p.k4),
            std::to_string(p.k_count), std::to_string(p.T), std::to_string(p.eps_pct),
            std::to_string(p.seed_A), std::to_string(p.n), std::to_string(p.d), std::to_string(p.seed_X)
        };
        GnFormRunSpec spec{};
        spec.layout_options.header_rows=2;
        spec.layout_options.top_separator=true;
        spec.layout_options.bottom_separator=true;
        spec.layout_options.hint_line=true;
        spec.layout_options.echo_line=true;
        spec.layout_options.status_rows=1;
        spec.layout_options.min_viewport_rows=12;
        spec.layout_options.min_viewport_columns=80;
        spec.values=values;
        spec.field_count=FIELD_COUNT;
        spec.prepare=prepare;
        spec.render=render;
        spec.change=change;
        spec.help=help;
        spec.validate=validate;
        const GnFormRunResult result=gn_form_run_session(spec);
        if(result!=GN_FORM_RUN_ACCEPT) {
            if(result==GN_FORM_RUN_ERROR)
                std::cerr<<"JL_PCA_K_MC_form: impossibile aprire form.\n";
            return false;
        }
        JLPCAKMCParams updated=p;
        updated.k1=std::stoi(values[0]);
        updated.k2=std::stoi(values[1]);
        updated.k3=std::stoi(values[2]);
        updated.k4=std::stoi(values[3]);
        updated.k_count=std::stoi(values[4]);
        updated.T=std::stoi(values[5]);
        updated.eps_pct=std::stoi(values[6]);
        updated.seed_A=std::stoi(values[7]);
        updated.n=std::stoi(values[8]);
        updated.d=std::stoi(values[9]);
        updated.seed_X=std::stoi(values[10]);
        p=updated; // commit solo dopo F10
        return true;
    }
} // JL_PCA_K_MC_form

namespace JL_CLASS_PCA_form {
    namespace {

        constexpr std::size_t FIELD_COUNT = 10;
        constexpr const char* HELP_TITLE =
            "JL PCA - classificazione cluster - HELP";

        struct FieldDef {
            int poslab;
            const char* label;
            const char* hint;
            GnFieldType type;
            int length;
            double lower, upper;
        };

        constexpr FieldDef field_defs[FIELD_COUNT] = {
            // PROIEZIONE
            {10, "k",      "Dimensione proiettata per JL + PCA",
                GN_FIELD_BOUNDED_NATURAL, 5, 2, 99999},
            {11, "eps %",  "Soglia JL in percentuale: 50=0.50",
                GN_FIELD_BOUNDED_NATURAL, 2, 1, 99},
            {12, "Seed A", "Seed della matrice gaussiana",
                GN_FIELD_BOUNDED_NATURAL, 9, 0, 999999999},

            // DATASET
            {20, "n",      "Numero punti (pari, minimo 4)",
                GN_FIELD_BOUNDED_NATURAL, 4, 4, 1000},
            {21, "d",      "Dimensione originale del dataset",
                GN_FIELD_BOUNDED_NATURAL, 5, 2, 99999},
            {22, "Seed X", "Seed di generazione del dataset",
                GN_FIELD_BOUNDED_NATURAL, 9, 0, 999999999},

            // GENERATORE
            {30, "Modo",   "0=Federico; 1=LeggeDiPotenza",
                GN_FIELD_BOUNDED_NATURAL, 1, 0, 1},
            {31, "D_ref",  "Distanza centroidi alla dimensione d_ref",
                GN_FIELD_BOUNDED_DECIMAL, 8, 0, 9999},
            {32, "d_ref",  "Dimensione di riferimento della legge di scala",
                GN_FIELD_BOUNDED_NATURAL, 5, 1, 99999},
            {33, "alfa",   "Esponente: 0=fissa; 0.5=radice(d); 1=lineare",
                GN_FIELD_BOUNDED_DECIMAL, 7, -1, 1}
        };


        constexpr int cell_left[4]  = {3,22,41,60};
        constexpr int cell_right[4] = {19,38,57,76};

        int field_row(const GnFormContext& ctx,int poslab) {
            return ctx.layout.viewport.top+2+3*(poslab/10-1);
        }


        void mask(const GnFormContext& ctx,void*) {
            const auto& l=ctx.layout;
            const int width=std::max(1,l.terminal_columns-1);

            gn_screen_clear();
            gn_screen_cursor_visible(0);

            fcn_form::write(l.header_top,1,
                " JL PCA - classificazione cluster ",width,GN_SCREEN_TITLE);
            fcn_form::write(l.header_top+1,3,
                "Centroidi, leave-one-out e grafici SVG",width-3);

            fcn_form::separator(l.top_separator_row,l.terminal_columns);

            const int top=l.viewport.top;
            fcn_form::write(top,3,
                "Rumore N(0,0.3^2) per coordinata; centroidi configurabili",width-3);
            fcn_form::write(top+1,3,
                "PROIEZIONE - k, epsilon e seed A",width-3);
            fcn_form::write(top+4,3,
                "DATASET - n, d e seed X",width-3);
            fcn_form::write(top+7,3,
                "CENTROIDI - Modo, D_ref, d_ref e alfa",width-3);

            fcn_form::separator(l.bottom_separator_row,l.terminal_columns);
            fcn_form::separator(l.status_separator_row,l.terminal_columns);
        }
        bool prepare(GnFormContext& ctx,void*) {
            if(!ctx.fields || !ctx.values || ctx.field_count!=FIELD_COUNT)
                return false;

            for(std::size_t i=0;i<FIELD_COUNT;++i) {
                const auto& def=field_defs[i];
                const int slot=def.poslab%10;

                ctx.fields[i]=GnEntrySpec{
                    field_row(ctx,def.poslab),
                    cell_right[slot]-def.length+1,
                    def.type,
                    static_cast<std::size_t>(def.length),
                    def.lower,def.upper,1,ctx.layout.echo_row
                };
            }
            return true;
        }
        void render(const GnFormContext& ctx,void* data) {
            if(!ctx.fields || !ctx.values || ctx.field_count!=FIELD_COUNT ||
               ctx.lab>=FIELD_COUNT) return;
            mask(ctx,data);
            for(std::size_t i=0;i<FIELD_COUNT;++i) {
                const auto& f=ctx.fields[i];
                const int left=cell_left[field_defs[i].poslab%10];
                const int width=f.column-left-1;
                fcn_form::write(f.row,left,
                    std::string(i==ctx.lab?"> ":"  ")+field_defs[i].label,width);
                fcn_form::write(f.row,f.column,
                    fcn_form::field_value(ctx.values[i],f.length),
                    static_cast<int>(f.length),GN_SCREEN_FIELD);
            }
            gn_screen_clear_line(ctx.layout.echo_row);
            const int width=std::max(1,ctx.layout.terminal_columns-1);
            fcn_form::write(ctx.layout.hint_row,2,
                field_defs[ctx.lab].hint,width-2,GN_SCREEN_MESSAGE);
            fcn_form::write(ctx.layout.status_top,2,
                "ESC Menu  F1 Help  HOME/END Form  CTRL+frecce Bordi  F10 Esegui",
                width-2,GN_SCREEN_STATUS);
            if(!ctx.message.empty())
                fcn_form::write(ctx.layout.echo_row,2,
                    ctx.message,width-2,GN_SCREEN_ERROR);
            gn_screen_flush();
        }

        GnFormChangeResult move_grid(GnEntryCommand cmd, GnFormContext& ctx) {
            const int pos=field_defs[ctx.lab].poslab;
            const int row=pos/10, col=pos%10;
            std::size_t next=ctx.lab;
            int best_p=std::numeric_limits<int>::max();
            int best_s=std::numeric_limits<int>::max();
            for (std::size_t i=0;i<FIELD_COUNT;++i) {
                const int p=field_defs[i].poslab,r=p/10,c=p%10;
                int primary=0,secondary=0;
                bool eligible=true;
                switch (cmd) {
                    case GN_ENTRY_LEFT:  eligible=r==row && c<col; primary=col-c; break;
                    case GN_ENTRY_RIGHT: eligible=r==row && c>col; primary=c-col; break;
                    case GN_ENTRY_UP:    eligible=r<row; primary=row-r; secondary=std::abs(c-col); break;
                    case GN_ENTRY_DOWN:  eligible=r>row; primary=r-row; secondary=std::abs(c-col); break;
                    case GN_ENTRY_CTRL_LEFT:  eligible=r==row; primary=c; break;
                    case GN_ENTRY_CTRL_RIGHT: eligible=r==row; primary=-c; break;
                    case GN_ENTRY_CTRL_UP:    eligible=c==col; primary=r; break;
                    case GN_ENTRY_CTRL_DOWN:  eligible=c==col; primary=-r; break;
                    case GN_ENTRY_HOME: primary=p; break;
                    case GN_ENTRY_END:  primary=-p; break;
                    default: eligible=false;
                }
                if (eligible && (primary<best_p ||
                    (primary==best_p && secondary<best_s))) {
                    best_p=primary;best_s=secondary;next=i;
                }
            }
            if (next==ctx.lab) gn_screen_beep();
            else ctx.lab=next;
            return GN_FORM_CHANGE_CONTINUE;
        }
        GnFormChangeResult change(GnEntryCommand cmd,GnFormContext& ctx,void*) {
            switch(cmd) {
                case GN_ENTRY_LEFT: case GN_ENTRY_RIGHT:
                case GN_ENTRY_UP: case GN_ENTRY_DOWN:
                case GN_ENTRY_CTRL_LEFT: case GN_ENTRY_CTRL_RIGHT:
                case GN_ENTRY_CTRL_UP: case GN_ENTRY_CTRL_DOWN:
                case GN_ENTRY_HOME: case GN_ENTRY_END:
                    return move_grid(cmd,ctx);
                case GN_ENTRY_PAGE_UP: case GN_ENTRY_PAGE_DOWN:
                case GN_ENTRY_CTRL_PAGE_UP: case GN_ENTRY_CTRL_PAGE_DOWN:
                    gn_screen_beep();
                    return GN_FORM_CHANGE_CONTINUE;
                default: return fcn_form::change_linear(cmd,ctx);
            }
        }
        void help(const GnFormContext& ctx,void*) {
            std::vector<std::string> lines {
                HELP_TITLE,
                "Modo 0: Federico. Modo 1: legge di potenza.",
                "Modo 1: D(d) = D_ref * (d/d_ref)^alfa. Con alfa=0, D(d)=D_ref.",
                "HOME/END: primo/ultimo campo. CTRL+frecce: estremi di riga/colonna.",
                "F1/ENTER/ESC chiude l'aiuto. Nel form F10 esegue, ESC annulla.",
                "Limiti ENTRY (min..max). D_ref e alfa accettano decimali."
            };
            for (const auto& f:field_defs) {
                std::ostringstream s;
                s<<f.label<<" ["<<static_cast<long long>(f.lower)
                 <<".."<<static_cast<long long>(f.upper)<<"]";
                lines.push_back(s.str());
            }
            gn_screen_clear();gn_screen_cursor_visible(0);
            const int width=std::max(1,ctx.layout.terminal_columns-1);
            int row=1;
            for(const auto& l:lines) {
                if (row>ctx.layout.terminal_rows) break;
                fcn_form::write(row,2,l,width-2,
                    row==1? GN_SCREEN_TITLE:GN_SCREEN_NORMAL);
                ++row;
            }
            gn_screen_flush();
            for(;;) {
                GnKeyEvent event{};
                const GnPollResult r=gn_pump_once(&event);
                if(r==GN_POLL_EMPTY){gn_cooperative_pause();continue;}
                if(r==GN_POLL_ERROR || event.code==GN_KEY_F1 ||
                   event.code==GN_KEY_ENTER || event.code==GN_KEY_ESCAPE)
                    return;
                gn_screen_beep();
            }
        }

        bool validate(GnFormContext& ctx,void*) {
            // Solo vincoli di merito / fra campi. Range dei singoli in ENTRY.
            try {
                const int k=std::stoi(ctx.values[0]);
                const int n=std::stoi(ctx.values[3]);
                const int d=std::stoi(ctx.values[4]);
                if(n%2 != 0) {
                    ctx.lab=3;
                    ctx.message="n deve essere pari (due classi bilanciate)";
                    return false;
                }
                if(k > d) {
                    ctx.lab=0;
                    ctx.message="k deve essere <= d";
                    return false;
                }
            } catch(const std::exception&) {
                ctx.message="Valore non interpretabile";
                return false;
            }
            return true;
        }
        std::string decimal_value(double value, int width) {
            const auto limit = static_cast<std::size_t>(width);
            for (int digits = width - 1; ; --digits) {
                std::ostringstream out;
                out << std::fixed << std::setprecision(digits) << value;
                std::string text = out.str();

                if (digits > 0) {
                    while (text.back() == '0') text.pop_back();
                    if (text.back() == '.') text.pop_back();
                }

                const std::size_t sign = text.front() == '-' ? 1 : 0;
                if (text.size() == limit + 1 && text.compare(sign, 2, "0.") == 0) {
                    text.erase(sign, 1);
                }

                if (text.size() <= limit || digits == 0) {
                    return text;
                }
            }
        }
    } // namespace interno
    bool prompt(JLClassPCAParams& p) {
        std::string values[FIELD_COUNT] = {
            std::to_string(p.k), std::to_string(p.eps_pct), std::to_string(p.seed_A),
            std::to_string(p.n), std::to_string(p.d), std::to_string(p.seed_X),
            std::to_string(p.modo_centroidi),
            decimal_value(p.D_ref, field_defs[7].length),
            std::to_string(p.d_ref),
            decimal_value(p.alfa, field_defs[9].length)
        };
        GnFormRunSpec spec{};
        spec.layout_options.header_rows=2;
        spec.layout_options.top_separator=true;
        spec.layout_options.bottom_separator=true;
        spec.layout_options.hint_line=true;
        spec.layout_options.echo_line=true;
        spec.layout_options.status_rows=1;
        spec.layout_options.min_viewport_rows=9;
        spec.layout_options.min_viewport_columns=80;
        spec.values=values;
        spec.field_count=FIELD_COUNT;
        spec.prepare=prepare;
        spec.render=render;
        spec.change=change;
        spec.help=help;
        spec.validate=validate;
        const GnFormRunResult result=gn_form_run_session(spec);
        if(result!=GN_FORM_RUN_ACCEPT) {
            if(result==GN_FORM_RUN_ERROR)
                std::cerr<<"JL_CLASS_PCA_form: impossibile aprire form.\n";
            return false;
        }
        for (auto& value : values) {
            if (value.empty()) value = "0";
        }

        JLClassPCAParams updated = p;
        updated.k = std::stoi(values[0]);
        updated.eps_pct = std::stoi(values[1]);
        updated.seed_A = std::stoi(values[2]);
        updated.n = std::stoi(values[3]);
        updated.d = std::stoi(values[4]);
        updated.seed_X = std::stoi(values[5]);
        updated.modo_centroidi = std::stoi(values[6]);
        updated.D_ref = std::stod(values[7]);
        updated.d_ref = std::stoi(values[8]);
        updated.alfa = std::stod(values[9]);
        p = updated; // commit solo dopo F10
        return true;    
    }
} // JL_CLASS_PCA_form


namespace JL_PCA_BENCH_form {
namespace {
    using Member = int JLPcaBenchParams::*;
    struct Field {
        const char* label;
        const char* hint;
        int width;
        double min, max;
        Member member;
        double JLPcaBenchParams::* decimal_member = nullptr;
    };
    constexpr Field fields[] = {
        {"n", "Numero di punti, pari per bilanciare i due cluster.", 4, 4, 1000, &JLPcaBenchParams::n},
        {"k", "Numero fisso di colonne dopo JL, minore del primo d.", 4, 2, 4999, &JLPcaBenchParams::k},
        {"eps %", "Soglia sulle distanze quadratiche, verificata fuori tempo.", 2, 1, 99, &JLPcaBenchParams::eps_pct},
        {"d iniziale", "Primo numero di colonne, maggiore di k.", 4, 3, 5000, &JLPcaBenchParams::d_min},
        {"d finale", "Ultimo limite per la progressione geometrica.", 4, 3, 5000, &JLPcaBenchParams::d_max},
        {"fattore d", "Moltiplicatore intero tra due valori successivi di d.", 2, 2, 10, &JLPcaBenchParams::d_factor},
        {"seed X", "Seed del generatore dei cluster, riusato per ogni d.", 9, 0, 999999999, &JLPcaBenchParams::seed_X},
        {"seed A", "Seed di A. Si rigenera la stessa proiezione per ogni ripetizione a d fisso.", 9, 0, 999999999, &JLPcaBenchParams::seed_A},
        {"ripetizioni", "Repliche cronometriche della stessa prova. Non sono Monte Carlo.", 2, 1, 20, &JLPcaBenchParams::repetitions},
        {"anche lordo", "0: solo netto. 1: ripete con i prodotti di verifica (puo' costare molto).", 1, 0, 1, &JLPcaBenchParams::include_gross},
        {"Gaussiana", "Gaussiana: 1=Si, 0=No.", 1, 0, 1, &JLPcaBenchParams::gaussian},
        {"Rademacher", "Rademacher: 1=Si, 0=No.", 1, 0, 1, &JLPcaBenchParams::rademacher},
        {"Sparse s", "0=esclusa, 1=Rademacher, 3=Achlioptas.", 2, 0, 99, &JLPcaBenchParams::sparse_s},
        {"Modo", "Centroidi: 0=Federico, 1=LeggeDiPotenza.", 1, 0, 1, &JLPcaBenchParams::modo_centroidi},
        {"D_ref", "Distanza nominale a d_ref (modo 1).", 8, 0, 9999, nullptr, &JLPcaBenchParams::D_ref},
        {"d_ref", "Dimensione di riferimento (modo 1).", 5, 1, 99999, &JLPcaBenchParams::d_ref},
        {"alfa", "Esponente di D(d)=D_ref*(d/d_ref)^alfa; 0=distanza fissa.", 7, -1, 1, nullptr, &JLPcaBenchParams::alfa},
    };
    constexpr std::size_t count = sizeof(fields) / sizeof(fields[0]);
    constexpr std::size_t first_matrix = 10;
    constexpr std::size_t first_centroid = first_matrix + 3;

    bool prepare(GnFormContext& c, void*) {
        if (!c.fields || !c.values || c.field_count != count) return false;
        for (std::size_t i = 0; i < count; ++i) {
            const auto& f = fields[i];
            const bool right_column = i >= first_matrix;
            const auto row = right_column ? i - first_matrix + (i >= first_centroid ? 2 : 0) : i;
            const int right = right_column ? 77 : 40;
            c.fields[i] = GnEntrySpec{
                c.layout.viewport.top + 2 + static_cast<int>(row),
                right - f.width + 1,
                f.decimal_member ? GN_FIELD_BOUNDED_DECIMAL : GN_FIELD_BOUNDED_NATURAL,
                static_cast<std::size_t>(f.width), f.min, f.max, 1, c.layout.echo_row
            };
        }
        return true;
    }

    void render(const GnFormContext& c, void*) {
        const auto& l = c.layout;
        const int w = l.terminal_columns - 1;
        gn_screen_clear();
        gn_screen_cursor_visible(0);
        fcn_form::write(l.header_top, 1, " JL - Benchmark PCA al crescere di d ", w, GN_SCREEN_TITLE);
        fcn_form::write(l.header_top + 1, 3, "Stesso input, stesso solver, confronto per coppie.", w - 3);
        fcn_form::separator(l.top_separator_row, l.terminal_columns);
        fcn_form::write(l.viewport.top, 3, "La costruzione di A viene sempre cronometrata.", w - 3);
        fcn_form::write(l.viewport.top + 1, 45, "Matrici JL", w - 45);
        fcn_form::write(l.viewport.top + 6, 45, "Centroidi", w - 45);
        for (std::size_t i = 0; i < count; ++i) {
            const auto& f = c.fields[i];
            const int left = i >= first_matrix ? 45 : 4;
            fcn_form::write(f.row, left, std::string(i == c.lab ? "> " : "  ") + fields[i].label,
                            f.column - left - 1);
            fcn_form::write(f.row, f.column, fcn_form::field_value(c.values[i], f.length),
                            static_cast<int>(f.length), GN_SCREEN_FIELD);
        }
        fcn_form::separator(l.bottom_separator_row, l.terminal_columns);
        fcn_form::separator(l.status_separator_row, l.terminal_columns);
        fcn_form::write(l.hint_row, 2, fields[c.lab].hint, w - 1, GN_SCREEN_MESSAGE);
        if (!c.message.empty())
            fcn_form::write(l.echo_row, 2, c.message, w - 1, GN_SCREEN_ERROR);
        fcn_form::write(l.status_top, 2, "ESC Menu    Frecce / TAB    F10 Esegui", w - 1, GN_SCREEN_STATUS);
        gn_screen_flush();
    }

    GnFormChangeResult change(GnEntryCommand cmd, GnFormContext& c, void*) {
        return fcn_form::change_linear(cmd, c);
    }

    bool validate(GnFormContext& c, void*) {
        // ENTRY accetta il campo vuoto come zero negli intervalli che lo ammettono.
        for (std::size_t i = 0; i < count; ++i)
            if (c.values[i].empty()) c.values[i] = "0";

        if (std::stoi(c.values[0]) % 2 != 0) {
            c.lab = 0;
            c.message = "n deve essere pari.";
        } else if (std::stoi(c.values[1]) >= std::stoi(c.values[3])) {
            c.lab = 1;
            c.message = "k deve essere minore di d iniziale.";
        } else if (std::stoi(c.values[4]) < std::stoi(c.values[3])) {
            c.lab = 4;
            c.message = "d finale deve essere almeno d iniziale.";
        } else if (std::stoi(c.values[first_matrix]) == 0 &&
                   std::stoi(c.values[first_matrix + 1]) == 0 &&
                   std::stoi(c.values[first_matrix + 2]) == 0) {
            c.lab = first_matrix;
            c.message = "Selezionare almeno una matrice JL.";
        } else {
            return true;
        }
        return false;
    }
}

bool prompt(JLPcaBenchParams& p) {
    std::string values[count];
    for (std::size_t i = 0; i < count; ++i) {
        const auto& f = fields[i];
        values[i] = f.decimal_member
            ? JL_CLASS_PCA_form::decimal_value(p.*f.decimal_member, f.width)
            : std::to_string(p.*f.member);
    }
    GnFormRunSpec spec{};
    spec.layout_options.header_rows = 2;
    spec.layout_options.top_separator = true;
    spec.layout_options.bottom_separator = true;
    spec.layout_options.hint_line = true;
    spec.layout_options.echo_line = true;
    spec.layout_options.status_rows = 1;
    spec.layout_options.min_viewport_rows = 12;
    spec.layout_options.min_viewport_columns = 80;
    spec.values = values;
    spec.field_count = count;
    spec.prepare = prepare;
    spec.render = render;
    spec.change = change;
    spec.validate = validate;
    const auto result = gn_form_run_session(spec);
    if (result == GN_FORM_RUN_ERROR)
        std::cerr << "Impossibile aprire il form benchmark JL + PCA.\n";
    if (result != GN_FORM_RUN_ACCEPT) return false;
    auto updated = p;
    for (std::size_t i = 0; i < count; ++i) {
        const auto& f = fields[i];
        if (f.decimal_member)
            updated.*f.decimal_member = std::stod(values[i]);
        else
            updated.*f.member = std::stoi(values[i]);
    }
    p = updated;
    return true;
}
} // namespace JL_PCA_BENCH_form

namespace JL_ERRORE_form {
namespace {
    using Member = int JLErroreParams::*;

    struct Field {
        const char* label;
        const char* hint;
        int width, min, max;
        Member member;
        unsigned mask; // bit 0..3 = prove 13.1..13.4
        bool right;
    };

    // Una sola tabella ENTRY; i campi non pertinenti non vengono creati.
    constexpr Field fields[] = {
        {"k", "Dimensione della proiezione, non superiore a d iniziale.", 5, 1, 99999, &JLErroreParams::k, 15, false},
        {"d iniziale", "Prima dimensione originaria.", 5, 1, 99999, &JLErroreParams::d_min, 15, false},
        {"Numero di d", "Numero di dimensioni distinte (inclusa quella iniziale).", 2, 1, 20, &JLErroreParams::n_rounds, 15, false},
        {"Fattore d", "Moltiplicatore intero tra dimensioni successive.", 2, 2, 10, &JLErroreParams::d_factor, 15, false},
        {"seed A", "Seme di A, riutilizzato per ogni dimensione.", 9, 0, 999999999, &JLErroreParams::seed_A, 15, false},
        {"n", "Numero di punti, pari per bilanciare i due cluster.", 4, 2, 1000, &JLErroreParams::n, 12, false},
        {"seed X", "Seme del dataset, riutilizzato per ogni dimensione.", 9, 0, 999999999, &JLErroreParams::seed_X, 12, false},
        {"eps %", "Tolleranza sulle distanze quadratiche: 30 = 0.30.", 2, 1, 99, &JLErroreParams::eps_pct, 8, false},
        {"Gaussiana", "1: esegui; 0: escludi.", 1, 0, 1, &JLErroreParams::gaussian, 15, true},
        {"Rademacher", "1: esegui; 0: escludi.", 1, 0, 1, &JLErroreParams::rademacher, 15, true},
        {"Sparse s (1)", "0: escludi; 1: Rademacher; 3: Achlioptas.", 2, 0, 99, &JLErroreParams::sparse_s1, 15, true},
        {"Sparse s (2)", "0: escludi; 10: sparse modificata.", 2, 0, 99, &JLErroreParams::sparse_s2, 15, true},
    };

    constexpr const char* titles[] = {
        "13.1 - Accuratezza della norma di Frobenius",
        "13.2 - Verifica del condizionamento",
        "13.3 - Errore numerico del prodotto",
        "13.4 - Impatto dell'errore sulle distanze"
    };

    struct Config {
        int prova;
        JLErroreParams initial;
        std::vector<std::size_t> active;
    };

    int entry_value(const std::string& value) {
        return value.empty() ? 0 : std::stoi(value);
    }

    JLErroreParams read_params(const std::string* values, const Config& cfg) {
        auto p = cfg.initial;
        for (std::size_t i = 0; i < cfg.active.size(); ++i)
            p.*fields[cfg.active[i]].member = entry_value(values[i]);
        return p;
    }

    // Stesso limite dimensionale dell'ENTRY d iniziale.
    // Nessuna potenza in floating point e nessuna moltiplicazione in overflow.
    int d_finale(const JLErroreParams& p) {
        constexpr int limit = fields[1].max;
        if (p.d_min < 1 || p.d_min > limit ||
            p.n_rounds < 1 || p.d_factor < 2) return 0;
        int d = p.d_min;
        for (int i = 1; i < p.n_rounds; ++i) {
            if (d > limit / p.d_factor) return 0;
            d *= p.d_factor;
        }
        return d;
    }

    bool prepare(GnFormContext& c, void* data) {
        const auto& cfg = *static_cast<const Config*>(data);
        if (!c.fields || !c.values || c.field_count != cfg.active.size())
            return false;
        int left_row = 0, right_row = 0;
        for (std::size_t i = 0; i < c.field_count; ++i) {
            const auto& f = fields[cfg.active[i]];
            const int row = f.right ? right_row++ : left_row++;
            const int right = f.right ? 77 : 40;
            c.fields[i] = GnEntrySpec{
                c.layout.viewport.top + 2 + row,
                right - f.width + 1,
                GN_FIELD_BOUNDED_NATURAL,
                static_cast<std::size_t>(f.width), static_cast<double>(f.min),
                static_cast<double>(f.max), 1, c.layout.echo_row
            };
        }
        return true;
    }

    void render(const GnFormContext& c, void* data) {
        const auto& cfg = *static_cast<const Config*>(data);
        const auto& l = c.layout;
        const int w = l.terminal_columns - 1;
        gn_screen_clear();
        gn_screen_cursor_visible(0);
        fcn_form::write(l.header_top, 1, titles[cfg.prova - 1], w, GN_SCREEN_TITLE);
        fcn_form::write(l.header_top + 1, 3, "JL - Errore numerico e condizionamento", w - 3);
        fcn_form::separator(l.top_separator_row, l.terminal_columns);
        fcn_form::write(l.viewport.top, 4, "Parametri della campagna", 36);
        fcn_form::write(l.viewport.top, 45, "Matrici JL", 32);

        for (std::size_t i = 0; i < c.field_count; ++i) {
            const auto& f = fields[cfg.active[i]];
            const auto& e = c.fields[i];
            const int left = f.right ? 45 : 4;
            fcn_form::write(e.row, left, std::string(i == c.lab ? "> " : "  ") + f.label,
                            e.column - left - 1);
            fcn_form::write(e.row, e.column, fcn_form::field_value(c.values[i], e.length),
                            static_cast<int>(e.length), GN_SCREEN_FIELD);
        }

        int last = 0;
        try {
            last = d_finale(read_params(c.values, cfg));
        } catch (const std::exception&) {
            // Durante l'editing un campo puo' non essere ancora valido.
        }
        fcn_form::write(l.viewport.top + 7, 45, "d finale (calcolata)", 24);
        fcn_form::write(l.viewport.top + 7, 70,
                        last ? std::to_string(last) : "n.d.", 8, GN_SCREEN_MESSAGE);

        fcn_form::separator(l.bottom_separator_row, l.terminal_columns);
        fcn_form::separator(l.status_separator_row, l.terminal_columns);
        fcn_form::write(l.hint_row, 2, fields[cfg.active[c.lab]].hint, w - 1, GN_SCREEN_MESSAGE);
        if (!c.message.empty())
            fcn_form::write(l.echo_row, 2, c.message, w - 1, GN_SCREEN_ERROR);
        fcn_form::write(l.status_top, 2, "ESC Menu    Frecce / TAB    F10 Esegui", w - 1, GN_SCREEN_STATUS);
        gn_screen_flush();
    }

    GnFormChangeResult change(GnEntryCommand cmd, GnFormContext& c, void*) {
        return fcn_form::change_linear(cmd, c);
    }

    bool validate(GnFormContext& c, void* data) {
        const auto& cfg = *static_cast<const Config*>(data);
        // I limiti dei singoli campi sono verificati da ENTRY.
        for (std::size_t i = 0; i < c.field_count; ++i)
            if (c.values[i].empty()) c.values[i] = "0";

        const auto p = read_params(c.values, cfg);
        auto reject = [&](Member field, const std::string& message) {
            for (std::size_t i = 0; i < cfg.active.size(); ++i)
                if (fields[cfg.active[i]].member == field) {
                    c.lab = i;
                    break;
                }
            c.message = message;
            return false;
        };

        if (cfg.prova >= 3 && p.n % 2 != 0)
            return reject(&JLErroreParams::n, "n deve essere pari.");
        if (p.k > p.d_min)
            return reject(&JLErroreParams::k, "k deve essere <= d iniziale.");
        if (!d_finale(p))
            return reject(&JLErroreParams::n_rounds,
                          "La progressione supera d = " + std::to_string(fields[1].max) + ".");
        if (!p.gaussian && !p.rademacher && !p.sparse_s1 && !p.sparse_s2)
            return reject(&JLErroreParams::gaussian, "Selezionare almeno una matrice JL.");
        return true;
    }
}

bool prompt(JLErroreParams& p, int prova) {
    if (prova < 1 || prova > 4) return false;
    Config cfg{prova, p, {}};
    std::vector<std::string> values;
    for (std::size_t i = 0; i < sizeof(fields) / sizeof(fields[0]); ++i) {
        if (fields[i].mask & (1u << (prova - 1))) {
            cfg.active.push_back(i);
            values.push_back(std::to_string(p.*fields[i].member));
        }
    }

    GnFormRunSpec spec{};
    spec.layout_options.header_rows = 2;
    spec.layout_options.top_separator = true;
    spec.layout_options.bottom_separator = true;
    spec.layout_options.hint_line = true;
    spec.layout_options.echo_line = true;
    spec.layout_options.status_rows = 1;
    spec.layout_options.min_viewport_rows = 10;
    spec.layout_options.min_viewport_columns = 80;
    spec.values = values.data();
    spec.field_count = values.size();
    spec.prepare = prepare;
    spec.render = render;
    spec.change = change;
    spec.validate = validate;
    spec.user_data = &cfg;
    const auto result = gn_form_run_session(spec);

    if (result == GN_FORM_RUN_ERROR)
        std::cerr << "Impossibile aprire il form JL - Errore numerico.\n";
    if (result != GN_FORM_RUN_ACCEPT) return false;
    p = read_params(values.data(), cfg);
    return true;
}
} // namespace JL_ERRORE_form

namespace JL_FREQ_form {
namespace {
    using Member = int JLFrequencyParams::*;
    struct Field {
        const char* label;
        const char* hint;
        int row, left, right, width;
        double min, max;
        Member member;
        double JLFrequencyParams::* decimal_member = nullptr;
    };
    constexpr Field fields[] = {
        {"n", "Numero di punti pari (due cluster bilanciati).", 1, 3, 35, 4, 4, 1000, &JLFrequencyParams::n},
        {"d", "Dimensione originaria.", 1, 43, 77, 5, 2, 99999, &JLFrequencyParams::d},
        {"seed X", "Seme del dataset.", 2, 3, 35, 9, 0, 999999999, &JLFrequencyParams::seed_X},
        {"seed A", "Stesso seme gaussiano per le due proiezioni.", 2, 43, 77, 9, 0, 999999999, &JLFrequencyParams::seed_A},
        {"delta %", "Probabilita' di fallimento complessiva: 5 = 0.05.", 3, 3, 35, 2, 1, 99, &JLFrequencyParams::delta_pct},
        {"eps 1 %", "Tolleranza sulla distanza quadratica del pannello 1.", 5, 3, 17, 2, 1, 99, &JLFrequencyParams::eps1_pct},
        {"k1", "0: usa k teorico; altrimenti k manuale, minore di d.", 5, 22, 38, 5, 0, 99999, &JLFrequencyParams::k1},
        {"eps 2 %", "Tolleranza sulla distanza quadratica del pannello 2.", 6, 3, 17, 2, 1, 99, &JLFrequencyParams::eps2_pct},
        {"k2", "0: usa k teorico; altrimenti k manuale, minore di d.", 6, 22, 38, 5, 0, 99999, &JLFrequencyParams::k2},
        {"Modo", "Centroidi: 0 Federico, 1 legge di potenza.", 8, 3, 35, 1, 0, 1, &JLFrequencyParams::modo_centroidi},
        {"D_ref", "Distanza nominale a d_ref in modo 1.", 8, 43, 77, 8, 0, 9999, nullptr, &JLFrequencyParams::D_ref},
        {"d_ref", "Dimensione di riferimento in modo 1.", 9, 3, 35, 5, 1, 99999, &JLFrequencyParams::d_ref},
        {"alfa", "Modo 1: D(d)=D_ref*(d/d_ref)^alfa.", 9, 43, 77, 7, -1, 1, nullptr, &JLFrequencyParams::alfa},
        {"Colore", "Intra/inter: 1 rosso/ciano, 2 verde/magenta, 3 blu/giallo.", 10, 3, 35, 1, 1, 3, &JLFrequencyParams::palette},
    };
    constexpr std::size_t count = sizeof(fields)/sizeof(fields[0]);
    constexpr std::size_t n_idx = 0, d_idx = 1, delta_idx = 4;
    constexpr std::size_t eps_idx[] = {5, 7}, k_idx[] = {6, 8};

    bool prepare(GnFormContext& c, void*) {
        if (!c.fields || !c.values || c.field_count != count) return false;
        for (std::size_t i = 0; i < count; ++i) {
            const auto& f = fields[i];
            c.fields[i] = GnEntrySpec{
                c.layout.viewport.top + f.row, f.right - f.width + 1,
                f.decimal_member ? GN_FIELD_BOUNDED_DECIMAL : GN_FIELD_BOUNDED_NATURAL,
                static_cast<std::size_t>(f.width), f.min, f.max, 1, c.layout.echo_row
            };
        }
        return true;
    }

    int integer(const std::string& value) {
        return value.empty() ? 0 : std::stoi(value);
    }

    int theoretical(const GnFormContext& c, std::size_t panel) {
        return jl_freq::k_guarantee(integer(c.values[n_idx]),
            integer(c.values[eps_idx[panel]]) / 100.0,
            integer(c.values[delta_idx]) / 100.0);
    }

    void render(const GnFormContext& c, void*) {
        const auto& l = c.layout;
        const int w = l.terminal_columns - 1, top = l.viewport.top;
        gn_screen_clear();
        gn_screen_cursor_visible(0);
        fcn_form::write(l.header_top, 1, "14 - JL - Poligoni di frequenza", w, GN_SCREEN_TITLE);
        fcn_form::write(l.header_top + 1, 3, "Distanze quadratiche, confronto di due proiezioni", w - 3);
        fcn_form::separator(l.top_separator_row, l.terminal_columns);
        fcn_form::write(top, 3, "DATASET E GARANZIA", w - 3);
        fcn_form::write(top + 4, 3, "PROIEZIONI (k=0: automatico)", w - 3);
        fcn_form::write(top + 7, 3, "CENTROIDI E PALETTE", w - 3);
        for (std::size_t i = 0; i < count; ++i) {
            const auto& e = c.fields[i];
            fcn_form::write(e.row, fields[i].left,
                std::string(i == c.lab ? "> " : "  ") + fields[i].label,
                e.column - fields[i].left - 1);
            fcn_form::write(e.row, e.column, fcn_form::field_value(c.values[i], e.length),
                static_cast<int>(e.length), GN_SCREEN_FIELD);
        }
        for (std::size_t panel = 0; panel < 2; ++panel) {
            std::string info = "k teorico: n.d.";
            try {
                const int kt = theoretical(c, panel);
                const int manual = integer(c.values[k_idx[panel]]);
                const int d = integer(c.values[d_idx]);
                info = "k teorico: " + std::to_string(kt);
                if (manual == 0 && kt >= d)
                    info += " [auto >= d]";
                else if (manual > 0)
                    info += " (manuale)";
            } catch (const std::exception&) {
                // Valori ancora incompleti durante l'editing.
            }
            fcn_form::write(top + 5 + static_cast<int>(panel), 43, info, w - 43, GN_SCREEN_MESSAGE);
        }
        fcn_form::write(top + 10, 43, "1 R-C  2 G-M  3 B-Y", w - 43, GN_SCREEN_MESSAGE);
        fcn_form::separator(l.bottom_separator_row, l.terminal_columns);
        fcn_form::separator(l.status_separator_row, l.terminal_columns);
        fcn_form::write(l.hint_row, 2, fields[c.lab].hint, w - 1, GN_SCREEN_MESSAGE);
        if (!c.message.empty())
            fcn_form::write(l.echo_row, 2, c.message, w - 1, GN_SCREEN_ERROR);
        fcn_form::write(l.status_top, 2, "ESC Menu    Frecce / TAB    F10 Esegui", w - 1, GN_SCREEN_STATUS);
        gn_screen_flush();
    }

    GnFormChangeResult change(GnEntryCommand cmd, GnFormContext& c, void*) {
        return fcn_form::change_linear(cmd, c);
    }

    bool validate(GnFormContext& c, void*) {
        // Range dei singoli campi: solo ENTRY. Qui regole fra campi.
        for (std::size_t i = 0; i < count; ++i)
            if (c.values[i].empty()) c.values[i] = "0";
        if (integer(c.values[n_idx]) % 2 != 0) {
            c.lab = n_idx;
            c.message = "n deve essere pari.";
            return false;
        }
        const int d = integer(c.values[d_idx]);
        for (std::size_t panel = 0; panel < 2; ++panel) {
            const int manual = integer(c.values[k_idx[panel]]);
            if (manual > 0 && manual >= d) {
                c.lab = k_idx[panel];
                c.message = "k manuale deve essere minore di d.";
                return false;
            }
            if (manual == 0 && theoretical(c, panel) >= d) {
                c.lab = k_idx[panel];
                c.message = "k automatico >= d: scegliere k manuale o cambiare i parametri.";
                return false;
            }
        }
        return true;
    }
}

bool prompt(JLFrequencyParams& p) {
    std::string values[count];
    for (std::size_t i = 0; i < count; ++i) {
        const auto& f = fields[i];
        values[i] = f.decimal_member
            ? JL_CLASS_PCA_form::decimal_value(p.*f.decimal_member, f.width)
            : std::to_string(p.*f.member);
    }
    GnFormRunSpec spec{};
    spec.layout_options.header_rows = 2;
    spec.layout_options.top_separator = true;
    spec.layout_options.bottom_separator = true;
    spec.layout_options.hint_line = true;
    spec.layout_options.echo_line = true;
    spec.layout_options.status_rows = 1;
    spec.layout_options.min_viewport_rows = 11;
    spec.layout_options.min_viewport_columns = 80;
    spec.values = values;
    spec.field_count = count;
    spec.prepare = prepare;
    spec.render = render;
    spec.change = change;
    spec.validate = validate;
    const auto result = gn_form_run_session(spec);
    if (result == GN_FORM_RUN_ERROR)
        std::cerr << "Impossibile aprire il form JL - Poligoni.\n";
    if (result != GN_FORM_RUN_ACCEPT) return false;
    auto updated = p;
    for (std::size_t i = 0; i < count; ++i) {
        const auto& f = fields[i];
        if (f.decimal_member)
            updated.*f.decimal_member = std::stod(values[i]);
        else
            updated.*f.member = integer(values[i]);
    }
    p = updated;
    return true;
}
} // namespace JL_FREQ_form

namespace JL_CHESS_form {
namespace {
    constexpr std::size_t count = 3;
    constexpr const char* labels[count] = {"ID partita", "Semimossa", "Case diverse max"};
    constexpr const char* hints[count] = {
        "ID Lichess di 8 caratteri, con maiuscole e minuscole.",
        "0 indica la posizione iniziale; 8 indica dopo la quarta mossa del Nero.",
        "Numero massimo di case diverse. Il report mostra tutte le soglie da 0 al massimo."
    };

    bool prepare(GnFormContext& ctx, void*) {
        const auto& l = ctx.layout;
        const int row = l.viewport.top + 1;
        ctx.fields[0] = GnEntrySpec{row, 25, GN_FIELD_TEXT, 8, 0, 0, 1, l.echo_row};
        ctx.fields[1] = GnEntrySpec{row + 1, 25, GN_FIELD_BOUNDED_NATURAL, 5, 0, 99999, 1, l.echo_row};
        ctx.fields[2] = GnEntrySpec{row + 2, 25, GN_FIELD_BOUNDED_NATURAL, 2, 0, 64, 1, l.echo_row};
        return true;
    }

    void render(const GnFormContext& ctx, void*) {
        const auto& l = ctx.layout;
        const int w = l.terminal_columns - 1;
        gn_screen_clear();
        gn_screen_cursor_visible(0);
        fcn_form::write(l.header_top, 1, " Scacchi - Ricerca di precedenti ", w, GN_SCREEN_TITLE);
        fcn_form::separator(l.top_separator_row, l.terminal_columns);
        for (std::size_t i = 0; i < count; ++i) {
            const auto& f = ctx.fields[i];
            fcn_form::write(f.row, 3, std::string(i == ctx.lab ? "> " : "  ") + labels[i], 20);
            fcn_form::write(f.row, f.column, fcn_form::field_value(ctx.values[i], f.length),
                            static_cast<int>(f.length), GN_SCREEN_FIELD);
        }
        fcn_form::separator(l.bottom_separator_row, l.terminal_columns);
        fcn_form::separator(l.status_separator_row, l.terminal_columns);
        fcn_form::write(l.hint_row, 2, hints[ctx.lab], w - 1, GN_SCREEN_MESSAGE);
        if (!ctx.message.empty())
            fcn_form::write(l.echo_row, 2, ctx.message, w - 1, GN_SCREEN_ERROR);
        fcn_form::write(l.status_top, 2, "ESC Menu    Frecce / TAB    F10 Cerca", w - 1, GN_SCREEN_STATUS);
        gn_screen_flush();
    }

    GnFormChangeResult change(GnEntryCommand command, GnFormContext& ctx, void*) {
        return fcn_form::change_linear(command, ctx);
    }

    bool validate(GnFormContext& ctx, void*) {
        const auto& id = ctx.values[0];
        if (id.size() == 8 &&
            id.find_first_not_of("0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz") == std::string::npos)
            return true;
        ctx.lab = 0;
        ctx.message = "Inserire un ID Lichess di 8 caratteri alfanumerici.";
        return false;
    }
}

bool prompt(JLChessParams& p) {
    std::string values[count]{p.game_id, std::to_string(p.ply), std::to_string(p.max_distance)};
    GnFormRunSpec spec{};
    spec.layout_options.header_rows = 1;
    spec.layout_options.top_separator = true;
    spec.layout_options.bottom_separator = true;
    spec.layout_options.hint_line = true;
    spec.layout_options.echo_line = true;
    spec.layout_options.status_rows = 1;
    spec.layout_options.min_viewport_rows = 5;
    spec.layout_options.min_viewport_columns = 80;
    spec.values = values;
    spec.field_count = count;
    spec.prepare = prepare;
    spec.render = render;
    spec.change = change;
    spec.validate = validate;
    const auto result = gn_form_run_session(spec);
    if (result == GN_FORM_RUN_ERROR)
        std::cerr << "Impossibile aprire il form Scacchi.\n";
    if (result != GN_FORM_RUN_ACCEPT) return false;
    p = {values[0], values[1].empty() ? 0 : std::stoi(values[1]),
         values[2].empty() ? 0 : std::stoi(values[2])};
    return true;
}
}
