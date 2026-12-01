// Copyright (C) 2019 - 2020 by Pedro Mendes, Rector and Visitors of the
// University of Virginia, University of Heidelberg, and University
// of Connecticut School of Medicine.
// All rights reserved.

// Copyright (C) 2017 - 2018 by Pedro Mendes, Virginia Tech Intellectual
// Properties, Inc., University of Heidelberg, and University of
// of Connecticut School of Medicine.
// All rights reserved.

// Copyright (C) 2013 - 2016 by Pedro Mendes, Virginia Tech Intellectual
// Properties, Inc., University of Heidelberg, and The University
// of Manchester.
// All rights reserved.

#ifndef QLAYOUT_SCENE_H
#define QLAYOUT_SCENE_H

#include <QGraphicsScene>
#include <QtCore/QSharedPointer>

#include <string>
#include <map>
#include "copasi/model/CMetab.h"
#include "copasi/layout/CLayout.h"

class CLayout;
class CLGraphicalObject;
class CLRenderResolver;
class CDataModel;
class CLRenderInformationBase;
class CQCopasiEffect;
class CCopasiSpringLayout;

class CQLayoutScene: public QGraphicsScene
{
  Q_OBJECT
public:
  CQLayoutScene(CLayout *layout, CDataModel* model = NULL, CLRenderInformationBase* renderInformation = NULL);
  virtual ~CQLayoutScene();
  void setResolver(CLRenderResolver* resolver);
  const CLRenderResolver* getResolver() const;
  CLRenderResolver * getResolver();
  void saveToFile(const std::string& fileName, const std::string& fileType = "pdf");
  void setLayout(CLayout *layout, CDataModel* model = NULL, CLRenderInformationBase* renderInformation = NULL);
  void setRenderInformation(CDataModel* model, CLRenderInformationBase* renderInformation);
  QGraphicsItem* getItemFor(const std::string& cn);
  const CLayout* getCurrentLayout() const;
  CLayout* getCurrentLayout();
  const CLRenderInformationBase* getCurrentRenderInfo() const;
  void updatePosition(const QString& key, const QPointF& newPos);
  void updateLock(const QString & key, bool locked);     // function to update the lock status of a graphical object
  void updateShow(const QString & kay, bool show);       // function to update the state whether to show control points of a reaction glyph
  void updateSplit(const QString & key, bool split);     // function to update the split status of a metabglyph
  void removeMetab(const CMetab * pMetab);               // function to remove a metabolite and its associated metabglyph(s) from the layout
  bool canSplit(const CLMetabGlyph * pMetabGlyph) const; // function to check whether the selected metabglyph can be split
  bool canMerge() const;                                 // function to check whether the selected metabglyphs can be merged
  void moveCurve(CLGeneralGlyph * curve, const CLPoint & delta);
public slots:
  void mergeSelected(); // function to merge mergable selected metabglyphs
  void recreate();
signals:
  void recreateNeeded();
protected:
  void initializeResolver(CDataModel* model, CLRenderInformationBase* renderInformation);
private:
  void addGlyph(const CLGraphicalObject* go);
  void fillFromLayout(const CLayout* layout);
  CCopasiSpringLayout * mpSpringLayout;
  bool isSideMetabolite(const CMetab * m) const;

  CLayout* mpLayout;
  CLRenderInformationBase* mpRender;
  QSharedPointer<CLRenderResolver> mpResolver;

  std::map< std::string, QGraphicsItem*> mItems;
};

#endif
