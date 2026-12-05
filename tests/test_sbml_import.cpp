// Copyright (C) 2021 - 2026 by Pedro Mendes, Rector and Visitors of the
// University of Virginia, University of Heidelberg, and University
// of Connecticut School of Medicine.
// All rights reserved.

#include "catch.hpp"

extern std::string getTestFile(const std::string & fileName);

#include <copasi/CopasiTypes.h>
#include <copasi/utilities/CCopasiException.h>
#include <copasi/sbml/SBMLUnitSupport.h>
#include <sbml/SBMLTypes.h>

#include <copasi/layout/CListOfLayouts.h>
#include <copasi/layout/CLayout.h>


TEST_CASE("importing linear model and create an SBML Layout for it", "[copasi][sbml][layout]")
{
  auto * dm = CRootContainer::addDatamodel();
  REQUIRE(dm->newModel(NULL, true));
  CModel* model = dm->getModel();
  REQUIRE(model != nullptr);

  if (model->getCompartments().size() == 0)
    model->createCompartment("compartment");

  const std::string compartment = model->getCompartments()[0].getObjectName();
  REQUIRE(model->createMetabolite("A", compartment) != nullptr);
  REQUIRE(model->createMetabolite("B", compartment) != nullptr);
  CReaction* reaction = model->createReaction("R1");
  REQUIRE(reaction != nullptr);
  REQUIRE(reaction->setReactionScheme("A -> B"));

  REQUIRE(dm->getListOfLayouts()->size() == 0);

  CLayout* layout = dm->createAutolayout("{\"max_iterations\":2}");
  REQUIRE(layout != nullptr);
  REQUIRE(dm->getListOfLayouts()->size() == 1);
  REQUIRE(&(*dm->getListOfLayouts())[0] == layout);

  auto sbml = dm->exportSBMLToString(NULL, 3, 1);
  REQUIRE(sbml.find("listOfLayouts") != std::string::npos);

  CRootContainer::removeDatamodel(dm);
}

TEST_CASE("importing linear model and test jacobian", "[copasi][sbml][jacobian]")
{
  auto * dm = CRootContainer::addDatamodel();
  auto test_file = getTestFile("test-data/chain2.xml");
  dm->importSBML(test_file, NULL, true);

  REQUIRE(dm->getModel() != nullptr);

  CMatrix< double > jacobian; 
  dm->getModel()->applyInitialValues();
  dm->getModel()->getMathContainer().calculateJacobian(jacobian, 1e-3, false, false);

  REQUIRE(int(jacobian(0, 0)) == -2);

  auto& jac = dm->getModel()->getJacobianAnnotation(false, 1e-3);
  std::stringstream str; 
  str << jac;

  auto jacobianString = str.str();
  REQUIRE(jacobianString.find("-2") != std::string::npos);

  CRootContainer::removeDatamodel(dm);
}

TEST_CASE("importing algebraic rules", "[copasi][sbml][algebraic]")
{

  auto * dm = CRootContainer::addDatamodel();

  dm->newModel(NULL, true);
  auto allMessages = CCopasiMessage::getAllMessageText();

  CCopasiMessage(CCopasiMessage::ERROR, "testing");

  std::string test_file = getTestFile("test-data/brusselator.cps");
  {
    dm->loadModel(test_file, NULL, true);
    allMessages = CCopasiMessage::getAllMessageText();
    REQUIRE(allMessages.empty());

    dm->loadFromFile(test_file, NULL, true);
    allMessages = CCopasiMessage::getAllMessageText();
    REQUIRE(allMessages.empty());
  }

  test_file = getTestFile("test-data/brusselator.gps");
  {
    dm->loadModel(test_file, NULL, true);
    allMessages = CCopasiMessage::getAllMessageText();
    REQUIRE(allMessages.empty());

    dm->loadFromFile(test_file, NULL, true);
    allMessages = CCopasiMessage::getAllMessageText();
    REQUIRE(allMessages.empty());
  }

  test_file = getTestFile("test-data/brusselator.xml");
  {
    dm->importSBML(test_file, NULL, true);
    dm->compile({&(dm->getModel()->getMathContainer())});
    allMessages = CCopasiMessage::getAllMessageText();
    REQUIRE(allMessages.empty());

    dm->loadFromFile(test_file, NULL, true);
    allMessages = CCopasiMessage::getAllMessageText();
    REQUIRE(allMessages.empty());
  }

  test_file = getTestFile("test-data/01142-sbml-l3v1.xml");
  dm->importSBML(test_file);
  
  allMessages = CCopasiMessage::getAllMessageText();
  REQUIRE(allMessages.find("algebraic rules that were ignored") != std::string::npos);

  REQUIRE(dm != NULL);
}

TEST_CASE("1: importing sbml files", "[copasi][sbml]")
{

  auto * dm = CRootContainer::addDatamodel();
  REQUIRE(dm != NULL);

  SECTION("unit import")
  {
    std::string test_file = getTestFile("test-data/unit_test.xml");
    auto* sbml_doc = readSBMLFromFile(test_file.c_str());
    REQUIRE(sbml_doc != nullptr);
    auto* sbml_mod = sbml_doc->getModel();
    REQUIRE(sbml_mod != nullptr);

    SBMLUnitSupport importer;
    importer.setLevelAndVersion(sbml_doc->getLevel(), sbml_doc->getVersion());

    SBMLUnitSupport::SUnitInfo UnitInfo_1;
    UnitInfo_1.pSBML = sbml_mod->getUnitDefinition("unit_1");
    REQUIRE(UnitInfo_1.pSBML != nullptr);

    REQUIRE(importer.createUnitExpressionFor(UnitInfo_1));
    REQUIRE(UnitInfo_1.expression == "l/(nmol*s)");

    SBMLUnitSupport::SUnitInfo UnitInfo_2;
    UnitInfo_2.pSBML = sbml_mod->getUnitDefinition("unit_2");
    REQUIRE(UnitInfo_2.pSBML != nullptr);

    REQUIRE(importer.createUnitExpressionFor(UnitInfo_2));
    REQUIRE(UnitInfo_2.expression == "d");

    SBMLUnitSupport::SUnitInfo UnitInfo_3;
    UnitInfo_3.pSBML = sbml_mod->getUnitDefinition("unit_3");
    REQUIRE(UnitInfo_3.pSBML != nullptr);

    REQUIRE(importer.createUnitExpressionFor(UnitInfo_3));
    REQUIRE((UnitInfo_3.expression == "1/(#*d)" || UnitInfo_3.expression == "1/(d*#)"));

    delete sbml_doc;
  }

  SECTION("volume units")
  {
    std::string test_file = getTestFile("test-data/volume_units.xml");
    auto * sbml_doc = readSBMLFromFile(test_file.c_str());
    REQUIRE(sbml_doc != nullptr);
    auto * sbml_mod = sbml_doc->getModel();
    REQUIRE(sbml_mod != nullptr);

    auto * unit = sbml_mod->getUnitDefinition("um3");
    REQUIRE(unit != nullptr);

    SBMLUnitSupport importer;
    importer.setLevelAndVersion(sbml_doc->getLevel(), sbml_doc->getVersion());

    SBMLUnitSupport::SUnitInfo UnitInfo_1;
    UnitInfo_1.pSBML = sbml_mod->getUnitDefinition("um3");
    REQUIRE(UnitInfo_1.pSBML != nullptr);

    REQUIRE(importer.createUnitExpressionFor(UnitInfo_1));
    REQUIRE(!UnitInfo_1.expression.empty());

    delete sbml_doc;

    auto* dm = CRootContainer::addDatamodel();
    REQUIRE(dm->importSBML(test_file) == true);
    const auto* model = dm->getModel();
    std::string model_units = model->getVolumeUnit();
    REQUIRE(model_units == UnitInfo_1.expression);

    // now export
    auto sbml_text = dm->exportSBMLToString(NULL, 3, 1);

    sbml_doc = readSBMLFromString(sbml_text.c_str());
    sbml_mod = sbml_doc->getModel();

    SBMLUnitSupport::SUnitInfo UnitInfo_2;
    UnitInfo_2.pSBML = sbml_mod->getUnitDefinition("volume");
    REQUIRE(UnitInfo_2.pSBML != nullptr);

    REQUIRE(importer.createUnitExpressionFor(UnitInfo_2));
    REQUIRE(model_units == UnitInfo_2.expression);
    delete sbml_doc;
  }

  SECTION("unit export")
  {
    REQUIRE(dm->newModel(NULL, true) == true);

    auto * mod = dm->getModel();
    REQUIRE(mod != nullptr);
    auto * p = mod->createModelValue("p1");
    REQUIRE(p != nullptr);
    p->setValue(1);
    p->setUnitExpression("d");

    p = mod->createModelValue("p2");
    REQUIRE(p != nullptr);
    p->setValue(1);
    p->setUnitExpression("1/(#*d)");

    CSBMLExporter exp;
    auto sbml = exp.exportModelToString(*dm, 2, 4);

    auto * doc = readSBMLFromString(sbml.c_str());
    REQUIRE(doc != nullptr);
    auto * sbml_mod = doc->getModel();
    REQUIRE(sbml_mod != nullptr);

    auto * unitdef = sbml_mod->getUnitDefinition("unit_0");
    REQUIRE(unitdef != nullptr);
    REQUIRE(unitdef->getNumUnits() == 1);
    auto * unit = unitdef->getUnit(0);
    REQUIRE(unit != nullptr);
    REQUIRE(unit->getScale() == 0);
    REQUIRE(unit->getMultiplier() == 86400);
    REQUIRE(unit->getExponent() == 1);
    REQUIRE(unit->getKind() == UNIT_KIND_SECOND);

    unitdef = sbml_mod->getUnitDefinition("unit_1");
    REQUIRE(unitdef != nullptr);
    REQUIRE(unitdef->getNumUnits() == 2);
    unit = unitdef->getUnit(0);
    REQUIRE(unit != nullptr);
    REQUIRE(unit->getScale() == 0);
    REQUIRE(unit->getMultiplier() == 86400);
    REQUIRE(unit->getExponent() == -1);
    REQUIRE(unit->getKind() == UNIT_KIND_SECOND);

    unit = unitdef->getUnit(1);
    REQUIRE(unit != nullptr);
    REQUIRE(unit->getScale() == 0);
    REQUIRE(unit->getMultiplier() == 1);
    REQUIRE(unit->getExponent() == -1);
    REQUIRE(unit->getKind() == UNIT_KIND_ITEM);

    pdelete(doc);
  }

  CRootContainer::removeDatamodel(dm);
}

#include <copasi/report/CDataHandler.h>

TEST_CASE("3: creating a new model testing avogadro", "[copasi][sbml]")
{
  auto * dm = CRootContainer::addDatamodel();
  REQUIRE(dm != nullptr);

  dm->newModel(NULL, true);

  auto * model = dm->getModel();
  double avo_num = 6e23;
  model->setAvogadro(avo_num, CCore::Framework::Concentration);
  auto * mv = model->createModelValue("avo");

  std::stringstream str;

  str << "<"
      << CObjectInterface::DataObject(model->getChildObject(CCommonName("Reference=Avogadro Constant")))->getValueObject()->getCN()
      << ">";

  mv->setInitialExpression(str.str());

  mv->setStatus(CModelEntity::Status::ASSIGNMENT);
  mv->setExpression(str.str());

  model->compileIfNecessary(NULL);

  // simulate
  auto & task = (*dm->getTaskList())["Time-Course"];
  CTrajectoryProblem * pProblem = static_cast< CTrajectoryProblem * >(task.getProblem());
  pProblem->setStepNumber(2);

  {
    auto dh = CDataHandler();
    dh.addDuringName(model->getModelValues()[0].getValueReference()->getCN());
    task.initialize(CCopasiTask::OUTPUT_UI, &dh, NULL);
    task.process(true);
    task.restore();

    REQUIRE(dh.getDuringData()[0][0] == avo_num);
  }

  {
    avo_num = 7e23;
    model->setAvogadro(avo_num, CCore::Framework::Concentration);
    auto dh = CDataHandler();
    dh.addDuringName(model->getModelValues()[0].getValueReference()->getCN());
    task.initialize(CCopasiTask::OUTPUT_UI, &dh, NULL);
    task.process(true);
    task.restore();

    REQUIRE(dh.getDuringData()[0][0] == avo_num);
  }

  CRootContainer::removeDatamodel(dm);
}

TEST_CASE("2: importing an sbml file and saving as COPASI file", "[copasi][sbml]")
{

  auto * dm = CRootContainer::addDatamodel();
  REQUIRE(dm != nullptr);

  std::string test_file = getTestFile("test-data/01776-sbml-l3v1.xml");

  REQUIRE(dm->importSBML(test_file) == true);

  // create model values for amounts:
  auto * model = dm->getModel();

for (auto & metab : model->getMetabolites())
    {
      std::stringstream str;
      str << metab.getObjectName() << "_amount";
      auto * mv = model->createModelValue(str.str());
      REQUIRE(mv != NULL);
      str.str("");
      str
          << "<"
          << metab.getConcentrationReference()->getCN()
          << "> * <"
          << metab.getCompartment()->getValueReference()->getCN()
          << ">";
      mv->setStatus(CModelEntity::Status::ASSIGNMENT);
      REQUIRE(mv->setExpression(str.str()).isSuccess());
      REQUIRE(mv->compile().isSuccess());
    }

  // simulate
  auto &task = (*dm->getTaskList())["Time-Course"];

  auto dh = CDataHandler();
  dh.addDuringName(model->getModelValues()[0].getValueReference()->getCN());

  task.initialize(CCopasiTask::OUTPUT_UI, &dh, NULL);
  task.process(true);
  task.restore();

  double val = dh.getDuringData()[0][0];

  std::string copasi_model = dm->saveModelToString();

  std::string sbml_model = dm->exportSBMLToString(NULL, 3, 1);

  CRootContainer::removeDatamodel(dm);
}

TEST_CASE("importing an SBML file multiple times", "[copasi][sbml]")
{
  auto * dm = CRootContainer::addDatamodel();
  REQUIRE(dm != nullptr);

  auto * pFunDB = CRootContainer::getFunctionList();
  REQUIRE(pFunDB->loadedFunctions().size() == 87);
  pFunDB->purgeUnusedUserDefinedFunctions();
  REQUIRE(pFunDB->loadedFunctions().size() == 83);

  std::string test_file = getTestFile("test-data/BIOMD0000000027_url.xml");

  REQUIRE(dm->importSBML(test_file) == true);
  REQUIRE(dm->importSBML(test_file) == true);
  REQUIRE(dm->importSBML(test_file) == true);

  std::string copasi_model = dm->saveModelToString();

  std::string sbml_model = dm->exportSBMLToString(NULL, 3, 1);

  CRootContainer::removeDatamodel(dm);
}

TEST_CASE("importing an SBML file and delete used function definition", "[copasi][sbml]")
{

  auto * dm = CRootContainer::addDatamodel();
  REQUIRE(dm != nullptr);

  std::string test_file = getTestFile("test-data/BIOMD0000000055_urn.xml");

  REQUIRE(dm->importSBML(test_file) == true);

  auto * pFunDB = CRootContainer::getFunctionList();

  for (int i = ((int)pFunDB->loadedFunctions().size()) - 1; i >= 0; --i)
    {
      auto & pFun = pFunDB->loadedFunctions()[i];

      if (!pFun.isReadOnly())
        {
          pFunDB->removeFunction(i);
        }
    }

  std::string copasi_model = dm->saveModelToString();

  std::string sbml_model = dm->exportSBMLToString(NULL, 3, 1);

  CRootContainer::removeDatamodel(dm);
}

TEST_CASE("SBML import / export of events with particle numbers", "[copasi][sbml]")
{
  auto * dm = CRootContainer::addDatamodel();
  REQUIRE(dm != nullptr);

  dm->newModel(NULL, true);

  auto * model = dm->getModel();

  model->createCompartment("compartment");

  REQUIRE(model->createMetabolite("A", "compartment") != NULL);
  model->createMetabolite("B", "compartment");
  model->createMetabolite("C", "compartment");

  // create event
  {
    auto * event = model->createEvent("event");
    std::stringstream str;
    str << "<" << model->getValueReference()->getCN() << "> > 1";
    event->setTriggerExpression(str.str());
    auto & assignments = event->getAssignments();
    assignments.clear();
    auto * assignment = new CEventAssignment(model->getMetabolites()[0].getConcentrationReference()->getCN(), model);
    assignment->setExpression("1");
    assignments.add(assignment);
    assignment = new CEventAssignment(model->getMetabolites()[1].getValueReference()->getCN(), model);
    assignment->setExpression("2");
    assignments.add(assignment);
    assignment = new CEventAssignment(model->getMetabolites()[2].getCN(), model);
    assignment->setExpression("3");
    assignments.add(assignment);
  }

  // save model as cps
  std::string cps_model = dm->saveModelToString();

  // save model as sbml
  std::string sbml_model = dm->exportSBMLToString(NULL, 3, 1);

  // load model from sbml
  try
    {
      bool result = dm->importSBMLFromString(sbml_model);
      REQUIRE(result == true);
    }
  catch (const CCopasiException& e)
    {
      std::cout << e.getMessage().getText() << std::endl;
      REQUIRE(false);
    }

  // get event
  model = dm->getModel();
  auto& event = model->getEvents()[0];

  // ensure that targets point to correct objects
  REQUIRE(event.getAssignments()[0].getTargetObject() == model->getMetabolites()[0].getConcentrationReference());
  REQUIRE(event.getAssignments()[1].getTargetObject() == model->getMetabolites()[1].getValueReference());
  REQUIRE(event.getAssignments()[2].getTargetObject() == model->getMetabolites()[2].getConcentrationReference());

  // export again for comparison
  std::string sbml_model_2 = dm->exportSBMLToString(NULL, 3, 1);

  CRootContainer::removeDatamodel(dm);
}

TEST_CASE("multi-compartment function call keeps local parameters", "[copasi][sbml]")
{
  // A direct call is not divided by volume when the reaction spans two
  // compartments. setFunction used to delete local parameters whose SBML ids
  // are not function variables, so the following reactions failed to import.
  const char* sbml =
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
    "<sbml xmlns=\"http://www.sbml.org/sbml/level2/version4\" level=\"2\" version=\"4\">"
    "  <model id=\"shared_local_parameter\">"
    "    <listOfFunctionDefinitions>"
    "      <functionDefinition id=\"shared_k_rev\">"
    "        <math xmlns=\"http://www.w3.org/1998/Math/MathML\">"
    "          <lambda>"
    "            <bvar><ci>k1</ci></bvar>"
    "            <bvar><ci>S</ci></bvar>"
    "            <bvar><ci>k2</ci></bvar>"
    "            <bvar><ci>P</ci></bvar>"
    "            <apply><minus/>"
    "              <apply><times/><ci>k1</ci><ci>S</ci></apply>"
    "              <apply><times/><ci>k2</ci><ci>P</ci></apply>"
    "            </apply>"
    "          </lambda>"
    "        </math>"
    "      </functionDefinition>"
    "      <functionDefinition id=\"local_add\">"
    "        <math xmlns=\"http://www.w3.org/1998/Math/MathML\">"
    "          <lambda>"
    "            <bvar><ci>a</ci></bvar>"
    "            <bvar><ci>S</ci></bvar>"
    "            <apply><plus/><ci>a</ci><ci>S</ci></apply>"
    "          </lambda>"
    "        </math>"
    "      </functionDefinition>"
    "    </listOfFunctionDefinitions>"
    "    <listOfCompartments>"
    "      <compartment id=\"gly\" size=\"1\"/>"
    "      <compartment id=\"cyt\" size=\"1\"/>"
    "    </listOfCompartments>"
    "    <listOfSpecies>"
    "      <species id=\"Gly_g\" compartment=\"gly\" initialConcentration=\"2\"/>"
    "      <species id=\"Gly_c\" compartment=\"cyt\" initialConcentration=\"1\"/>"
    "      <species id=\"Pyr_g\" compartment=\"gly\" initialConcentration=\"4\"/>"
    "      <species id=\"Pyr_c\" compartment=\"cyt\" initialConcentration=\"3\"/>"
    "    </listOfSpecies>"
    "    <listOfReactions>"
    "      <reaction id=\"GlyT_g\" reversible=\"true\">"
    "        <listOfReactants><speciesReference species=\"Gly_g\"/></listOfReactants>"
    "        <listOfProducts><speciesReference species=\"Gly_c\"/></listOfProducts>"
    "        <kineticLaw>"
    "          <math xmlns=\"http://www.w3.org/1998/Math/MathML\">"
    "            <apply>"
    "              <ci>shared_k_rev</ci>"
    "              <ci>GlyT_g_k</ci><ci>Gly_g</ci><ci>GlyT_g_k</ci><ci>Gly_c</ci>"
    "            </apply>"
    "          </math>"
    "          <listOfParameters>"
    "            <parameter id=\"GlyT_g_k\" value=\"9000\"/>"
    "          </listOfParameters>"
    "        </kineticLaw>"
    "      </reaction>"
    "      <reaction id=\"PyrT\" reversible=\"false\">"
    "        <listOfReactants><speciesReference species=\"Pyr_g\"/></listOfReactants>"
    "        <listOfProducts><speciesReference species=\"Pyr_c\"/></listOfProducts>"
    "        <kineticLaw>"
    "          <math xmlns=\"http://www.w3.org/1998/Math/MathML\">"
    "            <apply>"
    "              <ci>local_add</ci>"
    "              <ci>p</ci><ci>Pyr_g</ci>"
    "            </apply>"
    "          </math>"
    "          <listOfParameters>"
    "            <parameter id=\"p\" value=\"3.5\"/>"
    "          </listOfParameters>"
    "        </kineticLaw>"
    "      </reaction>"
    "      <reaction id=\"matched\" reversible=\"true\">"
    "        <listOfReactants><speciesReference species=\"Gly_g\"/></listOfReactants>"
    "        <listOfProducts><speciesReference species=\"Gly_c\"/></listOfProducts>"
    "        <kineticLaw>"
    "          <math xmlns=\"http://www.w3.org/1998/Math/MathML\">"
    "            <apply>"
    "              <ci>shared_k_rev</ci>"
    "              <ci>k1</ci><ci>Gly_g</ci><ci>k1</ci><ci>Gly_c</ci>"
    "            </apply>"
    "          </math>"
    "          <listOfParameters>"
    "            <parameter id=\"k1\" value=\"42\"/>"
    "          </listOfParameters>"
    "        </kineticLaw>"
    "      </reaction>"
    "    </listOfReactions>"
    "  </model>"
    "</sbml>";

  auto* dm = CRootContainer::addDatamodel();
  REQUIRE(dm != nullptr);

  try
    {
      REQUIRE(dm->importSBMLFromString(sbml));
    }
  catch (const CCopasiException&)
    {
      FAIL(CCopasiMessage::getAllMessageText());
    }

  CModel* model = dm->getModel();
  REQUIRE(model != nullptr);
  REQUIRE(model->getReactions().size() == 3);

  CReaction& transport = model->getReactions()["GlyT_g"];
  REQUIRE(transport.getFunction() != nullptr);
  REQUIRE(transport.getFunction()->getSBMLId() == "shared_k_rev");
  const CDataObject* kForward = transport.getParameterObjects("k1").at(0);
  const CDataObject* kReverse = transport.getParameterObjects("k2").at(0);
  REQUIRE(kForward != nullptr);
  REQUIRE(kForward == kReverse);
  REQUIRE(kForward->getObjectName() == "GlyT_g_k");
  REQUIRE(transport.getParameterValue("GlyT_g_k") == 9000);
  REQUIRE(transport.getParameterObjects("S").at(0) == model->findMetabByName("Gly_g"));
  REQUIRE(transport.getParameterObjects("P").at(0) == model->findMetabByName("Gly_c"));

  CReaction& mismatched = model->getReactions()["PyrT"];
  REQUIRE(mismatched.getFunction() != nullptr);
  REQUIRE(mismatched.getFunction()->getSBMLId() == "local_add");
  const CDataObject* coefficient = mismatched.getParameterObjects("a").at(0);
  REQUIRE(coefficient != nullptr);
  REQUIRE(coefficient->getObjectName() == "p");
  REQUIRE(mismatched.getParameterValue("p") == 3.5);
  REQUIRE(mismatched.getParameterObjects("S").at(0) == model->findMetabByName("Pyr_g"));

  CReaction& matched = model->getReactions()["matched"];
  REQUIRE(matched.getFunction() != nullptr);
  REQUIRE(matched.getFunction()->getSBMLId() == "shared_k_rev");
  const CDataObject* matchedForward = matched.getParameterObjects("k1").at(0);
  const CDataObject* matchedReverse = matched.getParameterObjects("k2").at(0);
  REQUIRE(matchedForward != nullptr);
  REQUIRE(matchedForward == matchedReverse);
  REQUIRE(matchedForward->getObjectName() == "k1");
  REQUIRE(matched.getParameterValue("k1") == 42);

  CRootContainer::removeDatamodel(dm);
}

TEST_CASE("importing sbml files with initial value annotations", "[copasi][sbml]")
{

  auto * dm = CRootContainer::addDatamodel();
  REQUIRE(dm != NULL);
  dm->newModel(NULL, true);

  auto * model = dm->getModel();
  auto * mv1 = model->createModelValue("A", 1);
  auto * mv2 = model->createModelValue("B");

  std::stringstream str;
  str << "1 / <" << mv1->getInitialValueReference()->getCN() << ">";

  mv2->setStatus(CModelEntity::Status::ASSIGNMENT);
  REQUIRE(mv2->setExpression(str.str()).isSuccess());

  model->compileIfNecessary(NULL);

  std::string sbml = dm->exportSBMLToString(NULL, 2, 4);

  {
    // if imported as initial expressions, we should have 2 model values
    REQUIRE(dm->importSBMLFromString(sbml, NULL, true, true, true));
    REQUIRE(dm->getModel()->getNumModelValues() == 2);
  }

  {
    // if imported without changing expressions we ought to have 3
    REQUIRE(dm->importSBMLFromString(sbml, NULL, true, true, false));
    REQUIRE(dm->getModel()->getNumModelValues() == 3);
  }

  CRootContainer::removeDatamodel(dm);
}

//#include <filesystem>
//#include <copasi/utilities/CCopasiException.h>
//
//namespace fs = std::filesystem;
//
//#include <copasi/math/CJitCompiler.h>
//
//TEST_CASE("2: importing biomodel files", "[copasi][sbml]")
//{
//  auto * dm = CRootContainer::addDatamodel();
//  REQUIRE(dm != NULL);
//
//  CJitCompiler::SetJitBufferSize(128000);
//
//  bool skip = true;
//
//  for (auto itEntry = fs::recursive_directory_iterator("/Development/temp-biomodels/original/");
//       itEntry != fs::recursive_directory_iterator();
//       ++itEntry)
//    {
//      const auto currentPath = itEntry->path();
//      const auto filenameStr = currentPath.filename().string();
//      if (filenameStr.find(".xml") == std::string::npos)
//        continue;
//
//      if (filenameStr.find("SED") != std::string::npos)
//        continue;
//
//      //if (skip && filenameStr.find("385") == std::string::npos)
//      //  continue;
//
//      skip = false;
//
//
//      try
//        {
//          bool result = dm->importSBML(currentPath.string(), NULL);
//          std::cout << std::setw(itEntry.depth() * 3) << "";
//          std::cout << "sbml:  " << filenameStr << ": " << result << '\n';
//}
//      catch (CCopasiException & ex)
//        {
//          std::cerr << "exception: " << ex.getMessage().getText() << '\n';
//}
//      catch (...)
//        {
//          std::cerr << "unknown exception!\n";
//}
//
//      // remove unused functions
//      dm->newModel(NULL, true);
//
//      auto & functions = CRootContainer::getFunctionList()->loadedFunctions();
//      for (int Index = functions.size() - 1; Index >= 0 ; --Index)
//      {
//          if (!functions[Index].isReadOnly())
//          CRootContainer::getFunctionList()->removeFunction(functions[Index].getKey());
//}
//
//}
//
//}
