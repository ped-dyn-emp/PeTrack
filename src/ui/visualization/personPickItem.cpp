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


#include "personPickItem.h"

#include "animation.h"
#include "personStorage.h"
#include "petrack.h"

#include <QGraphicsSceneMouseEvent>
#include <QPainter>
#include <limits>
#include <optional>

PersonPickItem::PersonPickItem(Petrack &petrack, const PersonStorage &storage, QGraphicsItem *parent) :
    QGraphicsObject(parent), mPetrack(petrack), mPersonStorage(storage)
{
    setVisible(false);
}

void PersonPickItem::startPicking(const std::set<int> &preselected)
{
    mSelected = preselected;
    setVisible(true);
}

void PersonPickItem::finishPicking()
{
    setVisible(false);
    emit pickingFinished();
}

QRectF PersonPickItem::boundingRect() const
{
    if(mPetrack.getImage())
    {
        return {
            static_cast<qreal>(-mPetrack.getImageBorderSize()),
            static_cast<qreal>(-mPetrack.getImageBorderSize()),
            static_cast<qreal>(mPetrack.getImage()->width()),
            static_cast<qreal>(mPetrack.getImage()->height())};
    }

    return {0, 0, 0, 0};
}

std::vector<size_t> PersonPickItem::pickablePersons(int frame) const
{
    const auto          onlyVisible = mPetrack.getPedestrianUserSelection();
    std::vector<size_t> persons;
    for(size_t i = 0; i < mPersonStorage.nbPersons(); ++i)
    {
        if((onlyVisible.empty() || onlyVisible.contains(i)) && mPersonStorage.at(i).trackPointExist(frame))
        {
            persons.push_back(i);
        }
    }
    return persons;
}

QRectF PersonPickItem::pickRect(size_t person, int frame) const
{
    const double  headSize = mPetrack.getHeadSize(nullptr, static_cast<int>(person), frame);
    const QPointF center   = mPersonStorage.at(person).trackPointAt(frame).pixelPoint().toQPointF();
    return {center.x() - (headSize / 2.), center.y() - (headSize / 2.), headSize, headSize};
}

void PersonPickItem::mousePressEvent(QGraphicsSceneMouseEvent *event)
{
    const int frame = mPetrack.getAnimation()->getCurrentFrameNum();
    if(event->button() == Qt::LeftButton)
    {
        // boxes may overlap, so pick the person whose box center is closest
        std::optional<size_t> closestPerson;
        qreal                 closestDistance = std::numeric_limits<qreal>::max();
        for(size_t person : pickablePersons(frame))
        {
            const QRectF rect = pickRect(person, frame);
            if(!rect.contains(event->pos()))
            {
                continue;
            }
            const QPointF diff     = rect.center() - event->pos();
            const qreal   distance = QPointF::dotProduct(diff, diff);
            if(distance < closestDistance)
            {
                closestDistance = distance;
                closestPerson   = person;
            }
        }

        if(closestPerson)
        {
            const int id = static_cast<int>(*closestPerson) + 1;
            if(!mSelected.erase(id))
            {
                mSelected.insert(id);
            }
            update();
            emit selectionChanged(mSelected);
            return;
        }
    }
    // not on a person
    event->ignore();
}

void PersonPickItem::paint(QPainter *painter, const QStyleOptionGraphicsItem * /*option*/, QWidget * /*widget*/)
{
    const int frame = mPetrack.getAnimation()->getCurrentFrameNum();
    QPen      pen;
    pen.setWidth(2);
    pen.setCosmetic(true);

    for(size_t person : pickablePersons(frame))
    {
        const bool selected = mSelected.contains(static_cast<int>(person) + 1);
        pen.setColor(selected ? Qt::green : Qt::yellow);
        painter->setPen(pen);
        painter->setBrush(selected ? QColor(0, 255, 0, 80) : Qt::transparent);
        painter->drawRect(pickRect(person, frame));
    }
}
