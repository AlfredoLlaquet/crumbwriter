#include "officetables.h"
#include <QSet>
#include <QTextBlock>
#include <QTextTable>
#include <QXmlStreamWriter>
#include <algorithm>
#include <cmath>

namespace DocumentFormats::OfficeXml {
QString local(const QDomElement &element)
{
    return element.tagName().section(u':', -1);
}

QString attr(const QDomElement &element, const QString &name)
{
    const auto attributes = element.attributes();
    for (int i = 0; i < attributes.size(); ++i) {
        const auto entry = attributes.item(i);
        if (entry.nodeName().section(u':', -1) == name) return entry.nodeValue();
    }
    return {};
}

QDomElement child(const QDomElement &parent, const QString &name)
{
    for (auto e = parent.firstChildElement(); !e.isNull(); e = e.nextSiblingElement())
        if (local(e) == name) return e;
    return {};
}
}

namespace DocumentFormats::OfficeTables {
using namespace OfficeXml;
using PrettyTable::Border;
using PrettyTable::Table;
namespace {
// Native column widths include the cell's two padding spaces. Relative sizing
// lets the office application fit the table to the available page width.
constexpr int pointsPerPosition = 4;
constexpr int twipsPerPosition = 20 * pointsPerPosition;
enum Edge { Top = 1, Right = 2, Bottom = 4, Left = 8 };
enum class Stroke { Fine, Heavy, Double };

Stroke stroke(Border style, bool outer)
{
    if (style == Border::Double) return Stroke::Double;
    if (style == Border::Thick || (style == Border::Mixed && outer)) return Stroke::Heavy;
    return Stroke::Fine;
}

Border borderStyle(Stroke outside, Stroke inside)
{
    if (outside == Stroke::Double) return Border::Double;
    if (outside == Stroke::Heavy) return inside == Stroke::Fine ? Border::Mixed : Border::Thick;
    return Border::Fine;
}

void wordWidth(QXmlStreamWriter &xml, const QString &tag, int width, const QString &unit)
{
    xml.writeEmptyElement("w:" + tag);
    xml.writeAttribute("w:w", QString::number(width));
    xml.writeAttribute("w:type", unit);
}

void writeCell(const QTextTableCell &cell, const ParagraphWriter &paragraph)
{
    for (auto it = cell.begin(); it != cell.end(); ++it) {
        const auto block = it.currentBlock();
        if (block.isValid()) paragraph(block);
    }
}

QString odtTableName(int id) { return "Table" + QString::number(id); }
QString columnStyle(int id, int c) { return odtTableName(id) + "Col" + QString::number(c + 1); }
QString cellStyle(int id, int edges) { return odtTableName(id) + "Cell" + QString::number(edges); }

int outerEdges(int r, int c, const Table &t)
{
    return (r == 0 ? Top : 0) | (c + 1 == t.widths.size() ? Right : 0)
         | (r + 1 == t.rows.size() ? Bottom : 0) | (c == 0 ? Left : 0);
}

QString odtBorder(Stroke value)
{
    if (value == Stroke::Double) return QStringLiteral("2.25pt double #000000");
    if (value == Stroke::Heavy) return QStringLiteral("1.5pt solid #000000");
    return QStringLiteral("0.5pt solid #000000");
}

void odtStyle(QXmlStreamWriter &xml, const QString &name, const QString &family)
{
    xml.writeStartElement("style:style");
    xml.writeAttribute("style:name", name);
    xml.writeAttribute("style:family", family);
}

double points(QString size)
{
    size = size.trimmed().toLower();
    if (size.size() <= 2) return 0;
    const QString unit = size.right(2);
    const double units = unit == "pt" ? 1 : unit == "in" ? 72 : unit == "cm" ? 72. / 2.54
                       : unit == "mm" ? 72. / 25.4 : unit == "pc" ? 12 : unit == "px" ? 0.75 : 0;
    bool ok = false;
    const double value = size.chopped(2).toDouble(&ok) * units;
    return ok && std::isfinite(value) && value > 0 ? value : 0;
}

int textWidth(double paddedPositions)
{
    if (!std::isfinite(paddedPositions) || paddedPositions <= 0) return 0;
    return qBound(1, int(std::round(qMin(paddedPositions, double(Table::maxWidth)))) - 2, Table::maxWidth);
}

Stroke wordStroke(const QDomElement &element)
{
    const auto type = attr(element, "val");
    if (type == "double" || type == "triple") return Stroke::Double;
    return attr(element, "sz").toInt() >= 8 ? Stroke::Heavy : Stroke::Fine;
}

QString odtProperty(const OdtStyles &styles, QString name, const QString &group, const QString &property,
                    const QString &general = {})
{
    QSet<QString> seen;
    while (!name.isEmpty() && !seen.contains(name)) {
        seen.insert(name);
        const auto style = styles.value(name);
        const auto props = child(style, group);
        auto value = attr(props, property);
        if (value.isEmpty() && !general.isEmpty()) value = attr(props, general);
        if (!value.isEmpty()) return value;
        name = attr(style, "parent-style-name");
    }
    return {};
}

Stroke odtStroke(const OdtStyles &styles, const QString &style, const QString &edge)
{
    const auto specification = odtProperty(styles, style, "table-cell-properties", "border-" + edge, "border");
    if (specification.contains("double")) return Stroke::Double;
    return points(specification.section(u' ', 0, 0)) >= 1 ? Stroke::Heavy : Stroke::Fine;
}

int repeated(const QDomElement &element, const QString &axis, int limit)
{
    if (limit < 1) return 0;
    const auto value = attr(element, "number-" + axis + "-repeated");
    if (value.isEmpty()) return 1;
    bool ok;
    const int count = value.toInt(&ok);
    return ok && count >= 1 && count <= limit ? count : 0;
}

// ODT can group rows or columns and compress identical neighbors. A merged or
// oversized foreign table falls back to the existing paragraph importer.
bool readOdtStructure(const QDomElement &parent, QList<QDomElement> &rows, QList<QDomElement> &cols)
{
    for (auto e = parent.firstChildElement(); !e.isNull(); e = e.nextSiblingElement()) {
        const auto name = local(e);
        if (name == "table-row" || name == "table-column") {
            const bool row = name == "table-row";
            auto &out = row ? rows : cols;
            const int limit = row ? Table::maxRows : (Table::maxWidth - 1) / 4;
            const int count = repeated(e, row ? "rows" : "columns", limit - int(out.size()));
            if (!count) return false;
            for (int i = 0; i < count; ++i) out.append(e);
        } else if (name == "table-header-rows" || name == "table-rows" || name == "table-row-group"
                   || name == "table-header-columns" || name == "table-columns" || name == "table-column-group") {
            if (!readOdtStructure(e, rows, cols)) return false;
        }
    }
    return true;
}
}

void writeWord(QXmlStreamWriter &xml, const QTextTable &frame, const Table &table, const ParagraphWriter &paragraph)
{
    xml.writeStartElement("w:tbl");
    xml.writeStartElement("w:tblPr");
    wordWidth(xml, "tblW", 5000, "pct");
    xml.writeStartElement("w:tblBorders");
    for (const auto *name : {"top", "left", "bottom", "right", "insideH", "insideV"}) {
        const QString edge = QString::fromLatin1(name);
        const auto value = stroke(table.border, !edge.startsWith("inside"));
        xml.writeEmptyElement("w:" + edge);
        xml.writeAttribute("w:val", value == Stroke::Double ? "double" : "single");
        xml.writeAttribute("w:sz", value == Stroke::Heavy ? "12" : value == Stroke::Double ? "18" : "4");
        xml.writeAttribute("w:color", "auto");
    }
    xml.writeEndElement();
    xml.writeEmptyElement("w:tblLayout");
    xml.writeAttribute("w:type", "fixed");
    xml.writeStartElement("w:tblCellMar");
    for (const auto *side : {"left", "right"}) wordWidth(xml, side, twipsPerPosition, "dxa");
    xml.writeEndElement();
    xml.writeEndElement();
    xml.writeStartElement("w:tblGrid");
    for (int width : table.widths) {
        xml.writeEmptyElement("w:gridCol");
        xml.writeAttribute("w:w", QString::number((width + 2) * twipsPerPosition));
    }
    xml.writeEndElement();
    for (int r = 0; r < frame.rows(); ++r) {
        xml.writeStartElement("w:tr");
        for (int c = 0; c < frame.columns(); ++c) {
            xml.writeStartElement("w:tc");
            xml.writeStartElement("w:tcPr");
            wordWidth(xml, "tcW", (table.widths[c] + 2) * twipsPerPosition, "dxa");
            xml.writeEndElement();
            writeCell(frame.cellAt(r, c), paragraph);
            xml.writeEndElement();
        }
        xml.writeEndElement();
    }
    xml.writeEndElement();
}

void writeOdtStyles(QXmlStreamWriter &xml, const Table &table, int id)
{
    odtStyle(xml, odtTableName(id), "table");
    xml.writeEmptyElement("style:table-properties");
    xml.writeAttribute("style:rel-width", "100%");
    xml.writeAttribute("table:align", "margins");
    xml.writeAttribute("table:border-model", "collapsing");
    xml.writeEndElement();
    for (int c = 0; c < table.widths.size(); ++c) {
        odtStyle(xml, columnStyle(id, c), "table-column");
        xml.writeEmptyElement("style:table-column-properties");
        xml.writeAttribute("style:column-width", QString::number((table.widths[c] + 2) * pointsPerPosition) + "pt");
        xml.writeAttribute("style:rel-column-width", QString::number(table.widths[c] + 2) + u'*');
        xml.writeEndElement();
    }
    QSet<int> styles;
    for (int r = 0; r < table.rows.size(); ++r) {
        for (int c = 0; c < table.widths.size(); ++c) {
            const int edges = outerEdges(r, c, table);
            if (styles.contains(edges)) continue;
            styles.insert(edges);
            odtStyle(xml, cellStyle(id, edges), "table-cell");
            xml.writeEmptyElement("style:table-cell-properties");
            xml.writeAttribute("fo:padding-left", "4pt");
            xml.writeAttribute("fo:padding-right", "4pt");
            xml.writeAttribute("fo:border-top", odtBorder(stroke(table.border, edges & Top)));
            xml.writeAttribute("fo:border-right", odtBorder(stroke(table.border, edges & Right)));
            xml.writeAttribute("fo:border-bottom", odtBorder(stroke(table.border, edges & Bottom)));
            xml.writeAttribute("fo:border-left", odtBorder(stroke(table.border, edges & Left)));
            xml.writeEndElement();
        }
    }
}

void writeOdt(QXmlStreamWriter &xml, const QTextTable &frame, const Table &table, int id, const ParagraphWriter &paragraph)
{
    xml.writeStartElement("table:table");
    xml.writeAttribute("table:name", odtTableName(id));
    xml.writeAttribute("table:style-name", odtTableName(id));
    for (int c = 0; c < frame.columns(); ++c) {
        xml.writeEmptyElement("table:table-column");
        xml.writeAttribute("table:style-name", columnStyle(id, c));
    }
    for (int r = 0; r < frame.rows(); ++r) {
        xml.writeStartElement("table:table-row");
        for (int c = 0; c < frame.columns(); ++c) {
            xml.writeStartElement("table:table-cell");
            xml.writeAttribute("table:style-name", cellStyle(id, outerEdges(r, c, table)));
            xml.writeAttribute("office:value-type", "string");
            writeCell(frame.cellAt(r,c), paragraph);
            xml.writeEndElement();
        }
        xml.writeEndElement();
    }
    xml.writeEndElement();
}

std::optional<Table> read(const QDomElement &element, bool odt, const OdtStyles &styles, const CellReader &cellText)
{
    QList<QDomElement> rows, columns;
    if (odt) {
        if (!readOdtStructure(element, rows, columns)) return {};
    } else {
        for (auto r = element.firstChildElement(); !r.isNull(); r = r.nextSiblingElement())
            if (local(r) == "tr") rows.append(r);
        const auto grid = child(element, "tblGrid");
        for (auto c = grid.firstChildElement(); !c.isNull(); c = c.nextSiblingElement())
            if (local(c) == "gridCol") columns.append(c);
    }
    if (rows.isEmpty() || rows.size() > Table::maxRows || columns.size() > (Table::maxWidth - 1) / 4) return {};
    Table result;
    QDomElement firstCell;
    int count = columns.size();
    qint64 cellTextSize = 0;
    for (const auto &row : rows) {
        QStringList cells;
        for (auto c = row.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) {
            const auto tag = local(c);
            if (tag == "covered-table-cell") return {};
            if (tag != (odt ? "table-cell" : "tc")) continue;
            const auto props = child(c, "tcPr");
            if (attr(c, "number-columns-spanned").toInt() > 1 || attr(c, "number-rows-spanned").toInt() > 1 ||
                attr(child(props, "gridSpan"), "val").toInt() > 1 || !child(props, "vMerge").isNull()) return {};
            if (firstCell.isNull()) firstCell = c;
            const int repeat = odt ? repeated(c, "columns", (Table::maxWidth - 1) / 4 - int(cells.size())) : 1;
            const int n = int(cells.size()) + repeat;
            if (!repeat || !Table::sizeError(rows.size(), n, 4 * n + 1).isEmpty()) return {};
            const auto value = cellText(c);
            cellTextSize += qint64(repeat) * value.size();
            if (cellTextSize > 8 * 1024 * 1024) return {};
            for (int i = 0; i < repeat; ++i) cells.append(value);
        }
        count = qMax(count, int(cells.size()));
        result.rows.append(std::move(cells));
    }
    if (count < 1 || !Table::sizeError(rows.size(), count, count * 4 + 1).isEmpty()) return {};
    for (auto &row : result.rows) while (row.size() < count) row.append(QString());
    // Foreign documents may omit a grid. In that case use the normal insert
    // width and divide it equally, honoring the minimum for a very wide table.
    const int defaultWidth = qMax(120, count * 4 + 1);
    const int fallback = (defaultWidth - 3 * count - 1) / count;
    QList<double> relative(count, 0.);
    double sum = 0;
    for (int i = 0; i < count; ++i) {
        int width = 0;
        if (i < columns.size()) {
            if (odt) {
                const auto style = attr(columns[i], "style-name");
                width = textWidth(points(odtProperty(styles, style, "table-column-properties", "column-width")) / pointsPerPosition);
                const auto ratio = odtProperty(styles, style, "table-column-properties", "rel-column-width");
                if (ratio.endsWith(u'*')) {
                    const auto value = ratio.chopped(1).toDouble();
                    if (std::isfinite(value) && value > 0) { relative[i] = value; sum += value; }
                }
            } else width = textWidth(attr(columns[i], "w").toDouble() / twipsPerPosition);
        }
        result.widths.append(width);
    }
    const bool relativeOnly = !result.widths.isEmpty() && std::all_of(result.widths.cbegin(), result.widths.cend(),
        [](int width) { return !width; });
    for (int i = 0; i < count; ++i) {
        if (result.widths[i]) continue;
        result.widths[i] = sum > 0 && relative[i] > 0
            ? textWidth((defaultWidth - count - 1) * (relative[i] / sum)) : fallback;
        result.widths[i] = qMax(1, result.widths[i]);
    }
    if (!result.fitImportedContents()) return {};
    // Resolve rounding of relative widths. If the contents require an extra
    // position, keep the already validated widths that accommodate them.
    if (relativeOnly && result.width() != defaultWidth) result.setWidth(defaultWidth);
    if (odt) {
        const auto firstStyle = attr(firstCell, "style-name");
        const auto outside = odtStroke(styles, firstStyle, "top");
        const auto inside = odtStroke(styles, firstStyle, count > 1 ? "right" : "bottom");
        result.border = borderStyle(outside, inside);
    } else {
        const auto borders = child(child(element, "tblPr"), "tblBorders");
        result.border = borderStyle(wordStroke(child(borders, "top")), wordStroke(child(borders, "insideH")));
    }
    return result;
}
}
