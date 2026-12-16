// Copyright (C) 2019 - 2026 by Pedro Mendes, Rector and Visitors of the
// University of Virginia, University of Heidelberg, and University
// of Connecticut School of Medicine.
// All rights reserved.

// Copyright (C) 2017 - 2018 by Pedro Mendes, Virginia Tech Intellectual
// Properties, Inc., University of Heidelberg, and University of
// of Connecticut School of Medicine.
// All rights reserved.

// Copyright (C) 2010 - 2016 by Pedro Mendes, Virginia Tech Intellectual
// Properties, Inc., University of Heidelberg, and The University
// of Manchester.
// All rights reserved.

// Copyright (C) 2008 - 2009 by Pedro Mendes, Virginia Tech Intellectual
// Properties, Inc., EML Research, gGmbH, University of Heidelberg,
// and The University of Manchester.
// All rights reserved.

#include "copasi/copasi.h"

#include "copasi/MIRIAM/CRDFGraph.h"
#include "copasi/MIRIAM/CCreator.h"
#include "copasi/MIRIAM/CRDFLiteral.h"
#include "copasi/MIRIAM/CModelMIRIAMInfo.h"

#include "copasi/CopasiDataModel/CDataModel.h"
#include "copasi/model/CModel.h"
#include "copasi/report/CKeyFactory.h"
#include "copasi/core/CRootContainer.h"

// static
CCreator * CCreator::fromData(const CData & data, CUndoObjectInterface * pParent)
{
  CCreator * pCreator = NULL;
  CDataContainer * pObjectParent = dynamic_cast< CDataContainer * >(pParent);

  if (pObjectParent != NULL)
    {
      CMIRIAMInfo * pMiriamInfo = dynamic_cast< CMIRIAMInfo * >(pObjectParent->getObjectAncestor("CMIRIAMInfo"));

      if (pMiriamInfo != NULL)
        {
          pCreator = pMiriamInfo->createCreator(data.getProperty(CData::OBJECT_NAME).toString());
          pObjectParent->remove(pCreator);
        }
    }

  return pCreator;
}

// virtual
void CCreator::destruct()
{
  CMIRIAMInfo * pMiriamInfo = dynamic_cast< CMIRIAMInfo * >(getObjectAncestor("CMIRIAMInfo"));

  if (pMiriamInfo != NULL)
    {
      pMiriamInfo->removeCreator(this);
      pMiriamInfo->save();
    }

  CDataContainer::destruct();
}

// virtual
CData CCreator::toData() const
{
  CData Data = CDataContainer::toData();

  Data.addProperty(CData::GIVEN_NAME, getGivenName());
  Data.addProperty(CData::FAMILY_NAME, getFamilyName());
  Data.addProperty(CData::EMAIL, getEmail());
  Data.addProperty(CData::ORGANIZATION, getORG());

  Data.removeProperty(CData::OBJECT_INDEX);
  Data.addProperty(CData::OBJECT_HASH, Data.hash());

  return Data;
}

// virtual
bool CCreator::applyData(const CData & data, CUndoData::CChangeSet & changes)
{
  bool success = CDataContainer::applyData(data, changes);

  if (data.isSetProperty(CData::GIVEN_NAME))
    {
      setGivenName(data.getProperty(CData::GIVEN_NAME).toString());
    }

  if (data.isSetProperty(CData::FAMILY_NAME))
    {
      setFamilyName(data.getProperty(CData::FAMILY_NAME).toString());
    }

  if (data.isSetProperty(CData::EMAIL))
    {
      setEmail(data.getProperty(CData::EMAIL).toString());
    }

  if (data.isSetProperty(CData::ORGANIZATION))
    {
      setORG(data.getProperty(CData::ORGANIZATION).toString());
    }

  CMIRIAMInfo * pMiriamInfo = dynamic_cast< CMIRIAMInfo * >(getObjectAncestor("CMIRIAMInfo"));

  if (pMiriamInfo != NULL)
    {
      return pMiriamInfo->save();
    }

  return success;
}

// virtual
void CCreator::createUndoData(CUndoData & undoData,
                              const CUndoData::Type & type,
                              const CData & oldData,
                              const CCore::Framework & framework) const
{
  CDataContainer::createUndoData(undoData, type, oldData, framework);

  if (type != CUndoData::Type::CHANGE)
    {
      return;
    }

  undoData.addProperty(CData::GIVEN_NAME, oldData.getProperty(CData::GIVEN_NAME), getGivenName());
  undoData.addProperty(CData::FAMILY_NAME, oldData.getProperty(CData::FAMILY_NAME), getFamilyName());
  undoData.addProperty(CData::EMAIL, oldData.getProperty(CData::EMAIL), getEmail());
  undoData.addProperty(CData::ORGANIZATION, oldData.getProperty(CData::ORGANIZATION), getORG());
  undoData.removeProperty(CData::OBJECT_INDEX);

  if (!undoData.empty())
    {
      undoData.addProperty(CData::OBJECT_HASH, oldData.getProperty(CData::OBJECT_HASH), toData().getProperty(CData::OBJECT_HASH));
    }
}

CCreator::CCreator(const std::string & objectName,
                   const CDataContainer * pParent):
  CDataContainer(objectName, pParent, "Creator"),
  mTriplet(),
  mNodePath(),
  mKey(CRootContainer::getKeyFactory()->add("Creator", this))
{}

CCreator::CCreator(const CRDFTriplet & triplet,
                   const std::string & objectName,
                   const CDataContainer * pParent)
  : CDataContainer(objectName, pParent, "Creator")
  , mTriplet(triplet)
  , mNodePath()
  , mKey(CRootContainer::getKeyFactory()->add("Creator", this))
  , mEncodingType(encodingType::unknown)
{
  if (!mTriplet)
    return;

  if (mTriplet.pObject->getDescendantsWithPredicate(CRDFPredicate::vcard4_hasEmail).size() > 0
      || mTriplet.pObject->getDescendantsWithPredicate(CRDFPredicate::vcard4_hasName).size() > 0
      || mTriplet.pObject->getDescendantsWithPredicate(CRDFPredicate::vcard4_family_name).size() > 0
      || mTriplet.pObject->getDescendantsWithPredicate(CRDFPredicate::vcard4_given_name).size() > 0
      || mTriplet.pObject->getDescendantsWithPredicate(CRDFPredicate::vcard4_fn).size() > 0
      || mTriplet.pObject->getDescendantsWithPredicate(CRDFPredicate::vcard4_organization_name).size() > 0)
    {
      mEncodingType = encodingType::vCard4;
    }
  else if (mTriplet.pObject->getDescendantsWithPredicate(CRDFPredicate::vcard_EMAIL).size() > 0
           || mTriplet.pObject->getDescendantsWithPredicate(CRDFPredicate::vcard_Family).size() > 0
           || mTriplet.pObject->getDescendantsWithPredicate(CRDFPredicate::vcard_Given).size() > 0
           || mTriplet.pObject->getDescendantsWithPredicate(CRDFPredicate::vcard_N).size() > 0
           || mTriplet.pObject->getDescendantsWithPredicate(CRDFPredicate::vcard_ORG).size() > 0
           || mTriplet.pObject->getDescendantsWithPredicate(CRDFPredicate::vcard_Orgname).size() > 0)
    {
      mEncodingType = encodingType::vCard;
    }

  mNodePath = mTriplet.pObject->getPath();
}

CCreator::CCreator(const CCreator & src,
                   const CDataContainer * pParent)
  : CDataContainer(src, pParent)
  , mTriplet(src.mTriplet)
  , mNodePath(src.mNodePath)
  , mKey(CRootContainer::getKeyFactory()->add("Creator", this))
  , mEncodingType(src.mEncodingType)
{}

CCreator::~CCreator()
{
  CRootContainer::getKeyFactory()->remove(mKey);
}

const CRDFTriplet & CCreator::getTriplet() const
{return mTriplet;}

const std::string & CCreator::getKey() const
{return mKey;}

const CCreator::encodingType & CCreator::getEncodingType() const
{
  return mEncodingType;
}

void CCreator::setEncodingType(const CCreator::encodingType & type)
{
  mEncodingType = type;
}

const std::string & CCreator::getFamilyName() const
{
  switch (mEncodingType)
    {
    case encodingType::vCard4:
      return mTriplet.pObject->getFieldValue(CRDFPredicate::vcard4_family_name);
      break;
    default:
      break;
    }

  return mTriplet.pObject->getFieldValue(CRDFPredicate::vcard_Family);
}

const std::string & CCreator::getGivenName() const
{
  switch (mEncodingType)
    {
    case encodingType::vCard4:
      return mTriplet.pObject->getFieldValue(CRDFPredicate::vcard4_given_name);
      break;
    default:
      break;
    }

  return mTriplet.pObject->getFieldValue(CRDFPredicate::vcard_Given);
}

const std::string & CCreator::getEmail() const
{
  switch (mEncodingType)
    {
    case encodingType::vCard4:
      return mTriplet.pObject->getFieldValue(CRDFPredicate::vcard4_hasEmail);
      break;
    default:
      break;
    }

  return mTriplet.pObject->getFieldValue(CRDFPredicate::vcard_EMAIL);
}

const std::string & CCreator::getORG() const
{
  switch (mEncodingType)
    {
    case encodingType::vCard4:
      return mTriplet.pObject->getFieldValue(CRDFPredicate::vcard4_organization_name);
      break;
    default:
      break;
    }

  return mTriplet.pObject->getFieldValue(CRDFPredicate::vcard_Orgname);
}

void CCreator::setFamilyName(const std::string & familyName)
{
  switch (mEncodingType)
    {
    case encodingType::vCard4:
      mTriplet.pObject->setFieldValue(familyName, CRDFPredicate::vcard4_family_name, mNodePath);
      break;
    default:
      mEncodingType = encodingType::vCard;
      mTriplet.pObject->setFieldValue(familyName, CRDFPredicate::vcard_Family, mNodePath);
      break;
    }
}

void CCreator::setGivenName(const std::string & givenName)
{
  switch (mEncodingType)
    {
    case encodingType::vCard4:
      mTriplet.pObject->setFieldValue(givenName, CRDFPredicate::vcard4_given_name, mNodePath);
      break;
    default:
      mEncodingType = encodingType::vCard;
      mTriplet.pObject->setFieldValue(givenName, CRDFPredicate::vcard_Given, mNodePath);
      break;
    }
}

void CCreator::setEmail(const std::string & Email)
{
  switch (mEncodingType)
    {
    case encodingType::vCard4:
      mTriplet.pObject->setFieldValue(Email, CRDFPredicate::vcard4_hasEmail, mNodePath);
      break;
    default:
      mEncodingType = encodingType::vCard;
      mTriplet.pObject->setFieldValue(Email, CRDFPredicate::vcard_EMAIL, mNodePath);
      break;
    }
}

void CCreator::setORG(const std::string & Orgname)
{
  switch (mEncodingType)
    {
    case encodingType::vCard4:
      mTriplet.pObject->setFieldValue(Orgname, CRDFPredicate::vcard4_organization_name, mNodePath);
      break;
    default:
      mTriplet.pObject->setFieldValue(Orgname, CRDFPredicate::vcard_Orgname, mNodePath);
      break;
    }
}
