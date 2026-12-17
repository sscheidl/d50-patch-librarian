#include "ui/bank_view.hpp"

#include "ui/presentation.hpp"
#include "ui/theme.hpp"

#include <QCoreApplication>
#include <QHeaderView>
#include <QMimeData>
#include <QPainter>

#include <algorithm>

namespace d50::ui {
namespace {

using application::ReverbStatus;
using application::SlotList;

// Slot numbers mean nothing in another running instance, so the type names the process.
const QString& slot_mime_type() {
    static const auto type =
        QStringLiteral("application/x-d50-librarian-slots-%1").arg(QCoreApplication::applicationPid());
    return type;
}

constexpr int cell_margin = 3;
constexpr int cell_padding = 7;

}  // namespace

void BankTableModel::set_project(const application::BankProject& project) {
    // Reverb markers depend on the whole project, so every cell may change.
    project_ = project;
    Q_EMIT dataChanged(index(0, 0), index(side - 1, side - 1));
}

std::size_t BankTableModel::slot_of(const QModelIndex& index) {
    return static_cast<std::size_t>(index.row()) * side + static_cast<std::size_t>(index.column());
}

QModelIndex BankTableModel::index_of(const std::size_t slot) const {
    return index(static_cast<int>(slot / side), static_cast<int>(slot % side));
}

int BankTableModel::rowCount(const QModelIndex& parent) const { return parent.isValid() ? 0 : side; }

int BankTableModel::columnCount(const QModelIndex& parent) const { return parent.isValid() ? 0 : side; }

QVariant BankTableModel::data(const QModelIndex& index, const int role) const {
    if (!checkIndex(index, CheckIndexOption::IndexIsValid)) return {};
    const auto slot = slot_of(index);
    const auto& entry = project_.slots[slot];
    if (!entry) {
        switch (role) {
        case Qt::DisplayRole: return tr("leer");
        case Qt::AccessibleTextRole: return tr("Slot %1, leer").arg(slot_text(slot));
        case OccupiedRole: return false;
        default: return {};
        }
    }

    const auto status = project_.reverb_status(*entry);
    const auto name = entry->patch.name().empty() ? tr("(ohne Namen)") : text(entry->patch.name());
    switch (role) {
    case Qt::DisplayRole: return name;
    case OccupiedRole: return true;
    case CategoryRole: return text(entry->category);
    case RatingRole: return entry->rating;
    case ReverbRole: return QStringLiteral("R%1").arg(entry->patch.reverb_type());
    case ReverbStatusRole: return static_cast<int>(status);
    case RangeIssueRole: return !check_parameters(entry->patch).empty();
    case Qt::ToolTipRole:
    case Qt::AccessibleTextRole: {
        auto description = tr("Slot %1, %2, Reverb %3: %4")
                               .arg(slot_text(slot), name)
                               .arg(entry->patch.reverb_type())
                               .arg(present(status).label);
        if (!entry->category.empty()) description += tr(", Kategorie %1").arg(text(entry->category));
        if (entry->rating != application::minimum_rating) {
            description += tr(", Bewertung %1").arg(rating_text(entry->rating));
        }
        return description;
    }
    default: return {};
    }
}

QVariant BankTableModel::headerData(const int section, const Qt::Orientation orientation, const int role) const {
    if (role == Qt::TextAlignmentRole) return Qt::AlignCenter;
    if (role != Qt::DisplayRole) return {};
    return orientation == Qt::Horizontal ? tr("Nummer %1").arg(section + 1) : tr("Bank %1").arg(section + 1);
}

Qt::ItemFlags BankTableModel::flags(const QModelIndex& index) const {
    if (!index.isValid()) return Qt::NoItemFlags;
    auto flags = Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsDropEnabled;
    if (project_.slots[slot_of(index)]) flags |= Qt::ItemIsDragEnabled;
    return flags;
}

QStringList BankTableModel::mimeTypes() const { return {slot_mime_type()}; }

QMimeData* BankTableModel::mimeData(const QModelIndexList& indexes) const {
    QByteArray encoded;
    for (const auto& index : indexes) encoded.append(static_cast<char>(slot_of(index)));
    auto* data = new QMimeData;  // owned by the drag operation
    data->setData(slot_mime_type(), encoded);
    return data;
}

bool BankTableModel::dropMimeData(const QMimeData* data, const Qt::DropAction action, int, int,
                                  const QModelIndex& parent) {
    if (action != Qt::MoveAction || !parent.isValid() || !data->hasFormat(slot_mime_type())) return false;
    SlotList moved;
    for (const char value : data->data(slot_mime_type())) {
        const auto slot = static_cast<std::size_t>(static_cast<unsigned char>(value));
        if (slot >= patch_count) return false;
        moved.push_back(slot);
    }
    if (moved.empty()) return false;
    Q_EMIT move_requested(moved, slot_of(parent));
    return true;
}

void SlotDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const {
    const bool occupied = index.data(BankTableModel::OccupiedRole).toBool();
    const bool selected = option.state.testFlag(QStyle::State_Selected);
    const bool focused = option.state.testFlag(QStyle::State_HasFocus);

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    const auto card = QRectF(option.rect).adjusted(cell_margin, cell_margin, -cell_margin, -cell_margin);
    painter->setBrush(selected ? theme::selection : occupied ? theme::card : theme::panel);
    // Selection and focus differ by line width and style, not by colour alone.
    painter->setPen(QPen(selected ? theme::gold : focused ? theme::blue : theme::border, selected || focused ? 2 : 1,
                         focused ? Qt::DashLine : Qt::SolidLine));
    painter->drawRoundedRect(card, 4, 4);

    auto area = card.toRect().adjusted(cell_padding, cell_padding - 2, -cell_padding, -cell_padding + 2);
    auto small = option.font;
    small.setPointSizeF(std::max(7.0, option.font.pointSizeF() * 0.85));
    const QFontMetrics small_metrics(small);
    const auto line = QRect(area.left(), area.top(), area.width(), small_metrics.height());

    painter->setFont(small);
    painter->setPen(theme::muted);
    painter->drawText(line, Qt::AlignLeft | Qt::AlignVCenter, slot_text(BankTableModel::slot_of(index)));
    if (occupied) {
        const auto reverb =
            present(static_cast<ReverbStatus>(index.data(BankTableModel::ReverbStatusRole).toInt()));
        auto marker = index.data(BankTableModel::ReverbRole).toString();
        if (!reverb.marker.isEmpty()) marker += u' ' + reverb.marker;
        painter->setPen(reverb.colour);
        painter->drawText(line, Qt::AlignRight | Qt::AlignVCenter, marker);
    }

    auto name_font = option.font;
    name_font.setBold(occupied);
    const QFontMetrics name_metrics(name_font);
    const QRect name_line(area.left(), line.bottom() + 3, area.width(), name_metrics.height());
    const int detail_top = std::max(name_line.bottom() + 2, area.bottom() - small_metrics.height() + 1);
    const QRect name_area(name_line.topLeft(), QPoint(area.right(), detail_top - 1));
    const auto name = index.data().toString();
    painter->setFont(name_font);
    painter->setPen(occupied ? theme::text : theme::muted);
    // A tall cell shows a long name on several lines; otherwise it is shortened visibly.
    if (name_area.contains(name_metrics.boundingRect(name_area, Qt::AlignLeft | Qt::TextWordWrap, name))) {
        painter->drawText(name_area, Qt::AlignLeft | Qt::TextWordWrap, name);
    } else {
        painter->drawText(name_line, Qt::AlignLeft | Qt::AlignVCenter,
                          name_metrics.elidedText(name, Qt::ElideRight, area.width()));
    }

    if (occupied) {
        const QRect detail_line(area.left(), detail_top, area.width(), small_metrics.height());
        const int rating = index.data(BankTableModel::RatingRole).toInt();
        const auto right = rating == application::minimum_rating ? QString() : QStringLiteral("★ %1").arg(rating);
        auto left = index.data(BankTableModel::CategoryRole).toString();
        painter->setFont(small);
        if (index.data(BankTableModel::RangeIssueRole).toBool()) {
            left = tr("Wertebereich!");
            painter->setPen(theme::red);
        } else {
            painter->setPen(theme::muted);
        }
        const int available = area.width() - small_metrics.horizontalAdvance(right) - cell_padding;
        painter->drawText(detail_line, Qt::AlignLeft | Qt::AlignVCenter,
                          small_metrics.elidedText(left, Qt::ElideRight, available));
        painter->setPen(theme::gold);
        painter->drawText(detail_line, Qt::AlignRight | Qt::AlignVCenter, right);
    }
    painter->restore();
}

QSize SlotDelegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex&) const {
    const QFontMetrics metrics(option.font);
    return {metrics.averageCharWidth() * 12 + 2 * (cell_margin + cell_padding),
            metrics.height() * 3 + 2 * (cell_margin + cell_padding)};
}

BankView::BankView(QWidget* parent) : QTableView(parent) {
    setModel(&model_);
    setItemDelegate(&delegate_);
    setShowGrid(false);
    setFrameShape(QFrame::NoFrame);
    setSelectionMode(ExtendedSelection);
    setSelectionBehavior(SelectItems);
    setEditTriggers(NoEditTriggers);
    setDragEnabled(true);
    setAcceptDrops(true);
    setDropIndicatorShown(true);
    setDragDropMode(DragDrop);
    setDefaultDropAction(Qt::MoveAction);
    setDragDropOverwriteMode(true);  // drop onto a slot, never between two slots
    setTabKeyNavigation(false);      // Tab leaves the matrix, arrow keys move inside
    setContextMenuPolicy(Qt::CustomContextMenu);
    setAccessibleName(tr("Bankmatrix mit 64 Slots"));

    const auto hint = delegate_.sizeHint([this] {
        QStyleOptionViewItem option;
        initViewItemOption(&option);
        return option;
    }(), {});
    for (auto* header : {horizontalHeader(), verticalHeader()}) {
        header->setSectionResizeMode(QHeaderView::Stretch);
        header->setSectionsClickable(false);
        header->setHighlightSections(false);
    }
    horizontalHeader()->setMinimumSectionSize(hint.width());
    verticalHeader()->setMinimumSectionSize(hint.height());
    setCurrentIndex(model_.index(0, 0));
}

SlotList BankView::selected_slots() const {
    SlotList slots;
    for (const auto& index : selectionModel()->selectedIndexes()) slots.push_back(BankTableModel::slot_of(index));
    std::sort(slots.begin(), slots.end());
    return slots;
}

void BankView::select_slots(const SlotList& slots) {
    if (slots.empty()) return;
    QItemSelection selection;
    for (const auto slot : slots) selection.select(model_.index_of(slot), model_.index_of(slot));
    selectionModel()->setCurrentIndex(model_.index_of(slots.front()), QItemSelectionModel::NoUpdate);
    selectionModel()->select(selection, QItemSelectionModel::ClearAndSelect);
}

std::size_t BankView::current_slot() const {
    return currentIndex().isValid() ? BankTableModel::slot_of(currentIndex()) : 0;
}

void BankView::selectionChanged(const QItemSelection& selected, const QItemSelection& deselected) {
    QTableView::selectionChanged(selected, deselected);
    Q_EMIT selection_changed();
}

}  // namespace d50::ui
