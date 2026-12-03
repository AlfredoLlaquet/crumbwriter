#include "prettytable.h"

#include <cstdio>
#include <cstdlib>
#include <random>

using namespace PrettyTable;

namespace {
void require(bool ok, const char *expression, int line)
{
    if (!ok) {
        std::fprintf(stderr, "Pretty Text table check failed at %d: %s\n", line, expression);
        std::exit(1);
    }
}
#define CHECK(x) require(bool(x), #x, __LINE__)

void fourStyles()
{
    const QString samples[] = {
        QStringLiteral("┌──────┬──────┐\n│ col1 │ col2 │\n├──────┼──────┤\n│ val1 │ val2 │\n└──────┴──────┘"),
        QStringLiteral("┏━━━━━━┳━━━━━━┓\n┃ col1 ┃ col2 ┃\n┣━━━━━━╋━━━━━━┫\n┃ val1 ┃ val2 ┃\n┗━━━━━━┻━━━━━━┛"),
        QStringLiteral("┏━━━━━━┯━━━━━━┓\n┃ col1 │ col2 ┃\n┠──────┼──────┨\n┃ val1 │ val2 ┃\n┗━━━━━━┷━━━━━━┛"),
        QStringLiteral("╔══════╦══════╗\n║ col1 ║ col2 ║\n╠══════╬══════╣\n║ val1 ║ val2 ║\n╚══════╩══════╝")
    };
    for (int i = 0; i < 4; ++i) {
        auto table = Table::create(2, 2, 15, Border(i));
        CHECK(table && table->widths == QList<int>({4,4}));
        CHECK(table->render().lines[1].size() == 15);
        table->rows = {{"col1","col2"},{"val1","val2"}};
        const auto output = table->render();
        CHECK(output.lines.join(u'\n') == samples[i]);
        auto source = output.lines;
        source.prepend("before");
        source.append("after");
        const auto parsed = parse(source, 1);
        CHECK(parsed && !parsed->repaired && parsed->layout.lines.size() == 5);
        CHECK(parsed->table.rows == table->rows && parsed->table.border == Border(i));
        CHECK(table->normalText() == "col1 col2\nval1 val2");
    }
}

void sizing()
{
    QString error;
    CHECK(!Table::create(1, 2, 8, Border::Fine, &error) && !error.isEmpty());
    CHECK(!Table::create(0, 1, 5, Border::Double));
    CHECK(!Table::create(1000000000, 1000000000, 1000000000, Border::Fine));
    auto narrow = Table::create(1, 2, 9, Border::Fine).value();
    narrow.rows[0] = {"A","B"};
    CHECK(narrow.render().lines[1] == u"│ A │ B │");
    CHECK(!narrow.addColumn(0, &error) && error.contains("column", Qt::CaseInsensitive));
    CHECK(!narrow.setCell(0, 0, QStringLiteral("🔴"), &error) && narrow.rows[0][0] == "A");
    CHECK(!narrow.deleteRow(0, &error) && error.contains("Delete Table"));
    CHECK(!narrow.setColumnWidth(0, 2, &error));
    CHECK(narrow.setWidth(13));
    CHECK(narrow.addColumn(0));
    CHECK(narrow.width() == 13 && narrow.rows[0] == QStringList({"A","","B"}));
    CHECK(narrow.deleteColumn(1) && narrow.width() == 13 && narrow.rows[0][1] == "B");
    CHECK(narrow.addRow(0) && narrow.rows[1] == QStringList({"",""}));
    CHECK(narrow.deleteRow(1));
    CHECK(narrow.setColumnWidth(0, 4));
    CHECK(narrow.width() == 13 && narrow.widths == QList<int>({4,2}));
    CHECK(narrow.setCell(0, 1, QStringLiteral("界")));
    const auto old = narrow.render().lines;
    CHECK(!narrow.setWidth(9) && narrow.render().lines == old);
    CHECK(!narrow.setColumnWidth(1, 1) && narrow.render().lines == old);
    auto one = Table::create(1,1,5,Border::Fine).value();
    CHECK(one.setColumnWidth(0, 12) && one.width() == 16 && one.widths[0] == 12);
    CHECK(one.setCell(0, 0, "last\n\n"));
    CHECK(parse(one.render().lines)->table.rows == one.rows);
    CHECK(one.setCell(0, 0, "\n"));
    CHECK(parse(one.render().lines)->table.rows == one.rows);
    CHECK(!one.setColumnWidth(0, 2147483647, &error) && one.width() == 16);
    auto three = Table::create(2, 3, 120, Border::Fine).value();
    CHECK(three.widths == QList<int>({37,37,36}));
    CHECK(three.setWidth(119) && three.width() == 119);
}

void importedWidths()
{
    auto t = Table::create(1,2,9,Border::Mixed).value();
    t.rows[0][1] = QStringLiteral("🔴");
    CHECK(t.fitImportedContents());
    CHECK(t.widths == QList<int>({1,2}) && t.width() == 10);
    CHECK(parse(t.render().lines)->table.rows == t.rows);
    auto tooTall = Table::create(1,1,Table::maxWidth,Border::Fine).value();
    tooTall.rows[0][0] = QString(260, u'\n');
    const auto original = tooTall;
    QString error;
    CHECK(!tooTall.fitImportedContents(&error) && !error.isEmpty());
    CHECK(tooTall.widths == original.widths && tooTall.rows == original.rows);
}

void safeRepair()
{
    const QStringList bad = {QStringLiteral("┌──────┼──────┐"),QStringLiteral("│ Ada │ Tea  │"),QStringLiteral("└──────┴──────┘")};
    auto p = parse(bad);
    CHECK(p && p->repaired);
    CHECK(p->layout.lines == bad);
    CHECK(p->table.render().lines[0] == u"┌──────┬──────┐");
    CHECK(p->table.render().lines[1] == u"│ Ada  │ Tea  │");
    CHECK(p->table.rows[0] == QStringList({"Ada","Tea"}));
    auto missing = parse({bad.first(),QStringLiteral("│ Ada  │ Tea  "),bad.last()});
    CHECK(missing && missing->repaired && missing->table.rows[0] == QStringList({"Ada","Tea"}));
    missing = parse({bad.first(),QStringLiteral("│ Ada    Tea  │"),bad.last()});
    CHECK(missing && missing->repaired && missing->table.rows[0] == QStringList({"Ada","Tea"}));
    CHECK(!parse({bad.first(),QStringLiteral("│ A│B text     │"),bad.last()}));
    CHECK(!parse({bad.first(),QStringLiteral("│ Extra │ here │ there │"),bad.last()}));
    CHECK(!parse({bad.first(),QStringLiteral("│ abc │"),bad.last()}));
    CHECK(!parse({bad.first(),"regular writing",bad.last()}));
    CHECK(!parse({bad.first(),bad[1]}));
    CHECK(!parse({bad.first(),bad[1],QStringLiteral("└──text───────┘")}));
    auto literal = Table::create(1,2,23,Border::Mixed).value();
    literal.rows[0] = {QStringLiteral("a │ b"), QStringLiteral("┃ text")};
    p = parse(literal.render().lines);
    CHECK(p && !p->repaired && p->table.rows == literal.rows);
    auto thick = Table::create(2, 2, 15, Border::Thick).value().render().lines;
    thick[0].replace(u'┳', u'┯');
    p = parse(thick);
    CHECK(p && p->repaired && p->table.border == Border::Thick);
}

void authoredSpacesAndLineBreaks()
{
    auto t = Table::create(1, 2, 19, Border::Fine).value();
    for (int width = 1; width <= 6; ++width) {
        CHECK(t.setColumnWidth(0, width));
        for (const QString &cell : QStringList{" ", "  ", "word ", "one  two", "   a  b    ",
                "A\n", "A\n\n", "\n\n", "\n B ", "a  \n  b\n   ", "a\u00a0 ", "x\u2007", "a\u00a0"}) {
            t.rows[0] = {cell, "a taller neighbor wrapping over several lines"};
            const auto layout = t.render();
            const auto read = parse(layout.lines);
            CHECK(read && !read->repaired && read->table.rows == t.rows);
            CHECK(read->table.render().lines == layout.lines);
            for (const auto& line : layout.lines) CHECK(displayWidth(line) == t.width());
            for (int n = 0; n <= cell.size(); ++n) {
                const auto point = read->layout.source({0, 0, n});
                const auto pos = read->layout.position(point.line, point.offset);
                CHECK(pos.row == 0 && pos.column == 0 && pos.offset == n);
            }
        }
    }
    t.rows[0] = {"123456\nnext", "x"};
    CHECK(t.render().lines.size() == 4); // two content lines, with one top and one bottom border
}

void caretMapping()
{
    auto t = Table::create(2, 2, 17, Border::Double).value();
    t.rows = {{QStringLiteral("éx"), QStringLiteral("long word")},{QStringLiteral("two"),QStringLiteral("four")}};
    const auto saved = t.render();
    const auto parsed = parse(saved.lines);
    CHECK(parsed && !parsed->repaired && parsed->table.rows == t.rows);
    for (const Layout *layout : {&saved, &parsed->layout}) {
        for (int r = 0; r < t.rows.size(); ++r) {
            for (int c = 0; c < t.widths.size(); ++c) {
                for (int i = 0; i <= t.rows[r][c].size(); ++i) {
                    const Source s = layout->source({r,c,i});
                    const Position p = layout->position(s.line,s.offset);
                    CHECK(p.row == r && p.column == c && p.offset == i);
                }
            }
        }
        CHECK(layout->position(0,0).row == 0);
        CHECK(layout->position(layout->lines.size() - 1,1000).row == 1);
        CHECK(layout->position(layout->lines.size() - 1,1000).column == 1);
    }
    const auto cell = saved.source({0,0,3});
    CHECK(cell.line == 1); // the short neighbor must never swallow trailing cursor movement
}

void unicodeAndWraps()
{
    CHECK(displayWidth(u"é 👩‍💻 🔵 🇪🇸 界") == 13);
    const QStringList words = {QStringLiteral("dog"),QStringLiteral("1. Ada"),QStringLiteral("é"),QStringLiteral("extraordinary"),QStringLiteral("A🔴b"),QStringLiteral("👩‍💻"),QStringLiteral("界字")};
    std::mt19937 generator(24);
    for (int width = 1; width <= 12; ++width) {
        auto t = Table::create(1, 2, width * 2 + 7, Border::Mixed).value();
        for (int sample = 0; sample < 40; ++sample) {
            QString original;
            for (int i = 0; i < 5; ++i) {
                if (i) {
                    const int separator = generator() % 8;
                    original += separator == 1 ? u"\n" : separator == 2 ? u"\n\n"
                        : separator == 3 ? u"  " : separator == 4 ? u"   " : u" ";
                }
                original += words[int(generator() % (width == 1 ? 4 : words.size()))];
            }
            t.rows[0] = {original,QStringLiteral("N")};
            const auto saved = t.render();
            for (const QString &line : saved.lines) CHECK(displayWidth(line) == t.width());
            const auto reopened = parse(saved.lines);
            CHECK(reopened && !reopened->repaired);
            CHECK(reopened->table.rows == t.rows);
            CHECK(reopened->table.render().lines == saved.lines);
        }
    }
}
}

int main()
{
    fourStyles();
    sizing();
    importedWidths();
    safeRepair();
    authoredSpacesAndLineBreaks();
    caretMapping();
    unicodeAndWraps();
    return 0;
}
