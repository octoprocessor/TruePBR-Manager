#pragma once

#include "core/PBRTextureSet.h"

#include <QDialog>
#include <QListWidget>
#include <QRadioButton>

#include <vector>

namespace tpbr
{

/// Picks the target set(s) and what to carry over when copying from one texture set into another.
///
/// Three choices: Settings only, Input files (checked slot by slot) or Everything. The source's identity
/// (name, match path, aliases, landscape EDIDs) is never copied - copyEntries() keeps it on the destination.
class CopyEntriesDialog : public QDialog
{
    Q_OBJECT

  public:
    CopyEntriesDialog(const std::vector<PBRTextureSet>& sets, int sourceIndex, QWidget* parent = nullptr);

    /// Indexes of the checked target sets, in list order.
    std::vector<int> targetIndices() const;

    /// What the user asked to copy.
    CopyEntriesOptions options() const;

  private:
    void updateOkButton();

    const std::vector<PBRTextureSet>& m_sets;
    int m_sourceIndex = -1;

    QListWidget* m_targetList = nullptr;
    QRadioButton* m_settingsRadio = nullptr;
    QRadioButton* m_inputsRadio = nullptr;
    QRadioButton* m_everythingRadio = nullptr;
    QListWidget* m_slotList = nullptr;

    static constexpr int RoleSlot = Qt::UserRole;
    static constexpr int SpecialChannelMaps = -1;
    static constexpr int SpecialCoatMaps = -2;
};

} // namespace tpbr
