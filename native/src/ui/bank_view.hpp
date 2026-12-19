#pragma once

#include "application/bank_editor.hpp"

#include <QAbstractTableModel>
#include <QStyledItemDelegate>
#include <QTableView>

namespace d50::ui {

// Read-only 8 x 8 projection of the working bank. Drops are requests for the
// controller; the model itself never edits the project.
class BankTableModel final : public QAbstractTableModel {
    Q_OBJECT

public:
    static constexpr int side = 8;

    enum Role {
        OccupiedRole = Qt::UserRole + 1,
        CategoryRole,
        RatingRole,
        ReverbRole,        // "R23"
        ReverbStatusRole,  // int(ReverbStatus)
        RangeIssueRole,    // bool
    };

    using QAbstractTableModel::QAbstractTableModel;

    void set_project(const application::BankProject& project);

    [[nodiscard]] static std::size_t slot_of(const QModelIndex& index);
    [[nodiscard]] QModelIndex index_of(std::size_t slot) const;

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] int columnCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    [[nodiscard]] QVariant headerData(int section, Qt::Orientation orientation, int role) const override;
    [[nodiscard]] Qt::ItemFlags flags(const QModelIndex& index) const override;

    [[nodiscard]] Qt::DropActions supportedDropActions() const override { return Qt::MoveAction; }
    [[nodiscard]] QStringList mimeTypes() const override;
    [[nodiscard]] QMimeData* mimeData(const QModelIndexList& indexes) const override;
    bool dropMimeData(const QMimeData* data, Qt::DropAction action, int row, int column,
                      const QModelIndex& parent) override;

Q_SIGNALS:
    void move_requested(const d50::application::SlotList& slots, std::size_t target);

private:
    application::BankProject project_;
};

class SlotDelegate final : public QStyledItemDelegate {
    Q_OBJECT

public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    [[nodiscard]] QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;
};

class BankView final : public QTableView {
    Q_OBJECT

public:
    explicit BankView(QWidget* parent = nullptr);

    [[nodiscard]] BankTableModel& table() noexcept { return model_; }
    [[nodiscard]] application::SlotList selected_slots() const;
    void select_slots(const application::SlotList& slots);
    [[nodiscard]] std::size_t current_slot() const;

Q_SIGNALS:
    void selection_changed();

protected:
    void selectionChanged(const QItemSelection& selected, const QItemSelection& deselected) override;

private:
    BankTableModel model_;
    SlotDelegate delegate_;
};

}  // namespace d50::ui
