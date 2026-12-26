#include "CopyEntriesDialog.h"

#include <QDialogButtonBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace tpbr
{

CopyEntriesDialog::CopyEntriesDialog(const std::vector<PBRTextureSet>& sets, int sourceIndex, QWidget* parent)
    : QDialog(parent), m_sets(sets), m_sourceIndex(sourceIndex)
{
    setWindowTitle(tr("Copy to Other Texture Sets"));
    setMinimumSize(460, 520);

    auto* layout = new QVBoxLayout(this);

    const QString sourceName = (sourceIndex >= 0 && sourceIndex < static_cast<int>(sets.size()))
                                   ? QString::fromStdString(sets[sourceIndex].name)
                                   : QString();
    layout->addWidget(new QLabel(tr("Copy from: %1").arg(sourceName), this));

    // Targets
    layout->addWidget(new QLabel(tr("To (check one or more):"), this));
    m_targetList = new QListWidget(this);
    for (int i = 0; i < static_cast<int>(sets.size()); ++i)
    {
        if (i == sourceIndex)
            continue;
        auto* item = new QListWidgetItem(QString::fromStdString(sets[i].name), m_targetList);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(Qt::Unchecked);
        item->setData(Qt::UserRole, i);
    }
    layout->addWidget(m_targetList, 1);

    // What to copy
    auto* whatBox = new QGroupBox(tr("What to copy"), this);
    auto* whatLayout = new QVBoxLayout(whatBox);

    m_settingsRadio = new QRadioButton(tr("Settings only (features, parameters, export sizes and formats)"), whatBox);
    m_inputsRadio = new QRadioButton(tr("Selected input files"), whatBox);
    m_everythingRadio = new QRadioButton(tr("Everything (settings, input files, tags and notes)"), whatBox);
    m_settingsRadio->setChecked(true);
    whatLayout->addWidget(m_settingsRadio);
    whatLayout->addWidget(m_inputsRadio);
    whatLayout->addWidget(m_everythingRadio);

    m_slotList = new QListWidget(whatBox);
    m_slotList->setMaximumHeight(170);
    if (sourceIndex >= 0 && sourceIndex < static_cast<int>(sets.size()))
    {
        const auto& src = sets[sourceIndex];
        for (const auto& [slot, entry] : src.textures)
        {
            auto* item = new QListWidgetItem(QString::fromUtf8(slotDisplayName(slot)), m_slotList);
            item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
            item->setCheckState(Qt::Unchecked);
            item->setData(RoleSlot, static_cast<int>(slot));
        }
        if (!src.channelMaps.empty())
        {
            auto* item = new QListWidgetItem(tr("RMAOS channel maps (split)"), m_slotList);
            item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
            item->setCheckState(Qt::Checked);
            item->setData(RoleSlot, SpecialChannelMaps);
        }
        if (src.coatMaps.valid())
        {
            auto* item = new QListWidgetItem(tr("Coat normal + roughness (2 files)"), m_slotList);
            item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
            item->setCheckState(Qt::Checked);
            item->setData(RoleSlot, SpecialCoatMaps);
        }
    }
    whatLayout->addWidget(m_slotList);

    auto* selectRow = new QHBoxLayout();
    auto* allButton = new QPushButton(tr("All"), whatBox);
    auto* noneButton = new QPushButton(tr("None"), whatBox);
    selectRow->addWidget(allButton);
    selectRow->addWidget(noneButton);
    selectRow->addStretch();
    whatLayout->addLayout(selectRow);

    layout->addWidget(whatBox);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    layout->addWidget(buttons);

    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_targetList, &QListWidget::itemChanged, this, [this](QListWidgetItem*) { updateOkButton(); });
    connect(m_inputsRadio, &QRadioButton::toggled, this, [this](bool)
            {
                m_slotList->setEnabled(m_inputsRadio->isChecked());
                updateOkButton();
            });
    connect(allButton, &QPushButton::clicked, this, [this]()
            {
                for (int i = 0; i < m_slotList->count(); ++i)
                    m_slotList->item(i)->setCheckState(Qt::Checked);
            });
    connect(noneButton, &QPushButton::clicked, this, [this]()
            {
                for (int i = 0; i < m_slotList->count(); ++i)
                    m_slotList->item(i)->setCheckState(Qt::Unchecked);
            });

    m_slotList->setEnabled(m_inputsRadio->isChecked());
    updateOkButton();
}

std::vector<int> CopyEntriesDialog::targetIndices() const
{
    std::vector<int> out;
    for (int i = 0; i < m_targetList->count(); ++i)
    {
        const auto* item = m_targetList->item(i);
        if (item->checkState() == Qt::Checked)
            out.push_back(item->data(Qt::UserRole).toInt());
    }
    return out;
}

CopyEntriesOptions CopyEntriesDialog::options() const
{
    CopyEntriesOptions out;
    if (m_everythingRadio->isChecked())
    {
        if (m_sourceIndex >= 0 && m_sourceIndex < static_cast<int>(m_sets.size()))
            return allEntries(m_sets[m_sourceIndex]);
        out.settings = true;
        out.channelMaps = true;
        out.coatMaps = true;
        out.metadata = true;
        return out;
    }

    if (m_settingsRadio->isChecked())
    {
        out.settings = true;
        return out;
    }

    for (int i = 0; i < m_slotList->count(); ++i)
    {
        const auto* item = m_slotList->item(i);
        if (item->checkState() != Qt::Checked)
            continue;
        const int code = item->data(RoleSlot).toInt();
        if (code == SpecialChannelMaps)
            out.channelMaps = true;
        else if (code == SpecialCoatMaps)
            out.coatMaps = true;
        else
            out.textureSlots.push_back(static_cast<PBRTextureSlot>(code));
    }
    return out;
}

void CopyEntriesDialog::updateOkButton()
{
    if (auto* buttons = findChild<QDialogButtonBox*>())
    {
        if (auto* ok = buttons->button(QDialogButtonBox::Ok))
            ok->setEnabled(!targetIndices().empty());
    }
}

} // namespace tpbr
