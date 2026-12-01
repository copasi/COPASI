// Copyright (C) 2017 by Pedro Mendes, Virginia Tech Intellectual
// Properties, Inc., University of Heidelberg, and University of
// of Connecticut School of Medicine.
// All rights reserved.

// Copyright (C) 2013 - 2016 by Pedro Mendes, Virginia Tech Intellectual
// Properties, Inc., University of Heidelberg, and The University
// of Manchester.
// All rights reserved.

#ifndef QSTYLED_GRAPHICS_ITEM
#define QSTYLED_GRAPHICS_ITEM

#include <QGraphicsItemGroup>

#include "copasi/qlayout/CQCopasiGraphicsItem.h"

class CLGraphicalObject;
class CLStyle;
class CLRenderResolver;
class QMouseEvent;
class CQStyledGraphicsItem : public QObject, public CQCopasiGraphicsItem, public QGraphicsItemGroup
{
  Q_OBJECT
public:
  // Enumeration for the lock state of a set of selected items
  enum class LockState
  {
    AllLocked,
    AllUnlocked,
    Mixed
  };
  CQStyledGraphicsItem(const CLGraphicalObject* go, const CLRenderResolver* resolver = NULL);
  virtual ~CQStyledGraphicsItem();

  void setLocked(bool locked); // function to set the lock status of the graphical object
  void setSplit(bool split);   // function to set the split status of the graphical object

protected:
  void contextMenuEvent(QGraphicsSceneContextMenuEvent * event);
  void mouseReleaseEvent(QGraphicsSceneMouseEvent* event);
  void mousePressEvent(QGraphicsSceneMouseEvent * event);
  virtual QVariant itemChange(GraphicsItemChange change, const QVariant &value);
  void paint(QPainter * painter, const QStyleOptionGraphicsItem * option, QWidget * widget) override;

  bool mWasMoved;

private:
  const CLGraphicalObject * mpGraphicalObject; // pointer to the associated graphical object (used for split status)
};

#endif
