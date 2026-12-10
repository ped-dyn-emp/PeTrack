/*
 * PeTrack - Software for tracking pedestrians movement in videos
 * Copyright (C) 2026 Forschungszentrum Jülich GmbH, IAS-7
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */


#ifndef PETRACK_PERSONPICKITEM_H
#define PETRACK_PERSONPICKITEM_H

#include <QGraphicsObject>
#include <set>
#include <vector>

class Petrack;
class PersonStorage;

/**
 * Lets the user pick persons by clicking on them in the view.
 *
 * While active, a box of head size is drawn around every person in the current frame. Clicking a box toggles the
 * selection of that person and emits selectionChanged. Pressing Escape or calling finishPicking ends the picking.
 * Clicks outside of the boxes are passed on (so you can still move around by dragging with the mouse).
 */
class PersonPickItem : public QGraphicsObject
{
    Q_OBJECT
private:
    Petrack             &mPetrack;
    const PersonStorage &mPersonStorage;
    std::set<int>        mSelected; // selected person ids (1-based)

public:
    PersonPickItem(Petrack &petrack, const PersonStorage &storage, QGraphicsItem *parent = nullptr);

    void startPicking(const std::set<int> &preselected);
    void finishPicking();

    QRectF boundingRect() const override;
    void   paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;

signals:
    void selectionChanged(const std::set<int> &selected);
    void pickingFinished();

protected:
    void mousePressEvent(QGraphicsSceneMouseEvent *event) override;

private:
    std::vector<size_t> pickablePersons(int frame) const;
    QRectF              pickRect(size_t person, int frame) const;
};


#endif // PETRACK_PERSONPICKITEM_H
