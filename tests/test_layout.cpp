// Copyright (C) 2026 by Pedro Mendes, Rector and Visitors of the
// University of Virginia, University of Heidelberg, and University
// of Connecticut School of Medicine.
// All rights reserved.

#include "catch.hpp"

#include <random>

#include <copasi/CopasiTypes.h>
#include <copasi/utilities/CCopasiMessage.h>
#include <copasi/layout/CAutolayout.h>
#include <copasi/layout/CCopasiSpringLayout.h>
#include <copasi/layout/CLayout.h>
#include <copasi/layout/CListOfLayouts.h>

namespace
{

CModel* buildTwoSpeciesModel(CDataModel* dm)
{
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
  return model;
}

template <class Vector>
void reverseAddressOrder(Vector& vector)
{
  for (size_t i = 0; i + 1 < vector.size(); ++i)
    {
      size_t highest = i;

      for (size_t j = i + 1; j < vector.size(); ++j)
        if (&vector[j] > &vector[highest])
          highest = j;

      if (highest != i)
        vector.swap(i, highest);
    }
}

void requireSamePositions(const CLayout& left, const CLayout& right)
{
  REQUIRE(left.getListOfMetaboliteGlyphs().size() == right.getListOfMetaboliteGlyphs().size());
  REQUIRE(left.getListOfCompartmentGlyphs().size() == right.getListOfCompartmentGlyphs().size());
  REQUIRE(left.getListOfReactionGlyphs().size() == right.getListOfReactionGlyphs().size());

  for (size_t i = 0; i < left.getListOfMetaboliteGlyphs().size(); ++i)
    {
      REQUIRE(left.getListOfMetaboliteGlyphs()[i].getX() == right.getListOfMetaboliteGlyphs()[i].getX());
      REQUIRE(left.getListOfMetaboliteGlyphs()[i].getY() == right.getListOfMetaboliteGlyphs()[i].getY());
    }

  for (size_t i = 0; i < left.getListOfCompartmentGlyphs().size(); ++i)
    {
      REQUIRE(left.getListOfCompartmentGlyphs()[i].getX() == right.getListOfCompartmentGlyphs()[i].getX());
      REQUIRE(left.getListOfCompartmentGlyphs()[i].getY() == right.getListOfCompartmentGlyphs()[i].getY());
    }

  for (size_t i = 0; i < left.getListOfReactionGlyphs().size(); ++i)
    {
      REQUIRE(left.getListOfReactionGlyphs()[i].getX() == right.getListOfReactionGlyphs()[i].getX());
      REQUIRE(left.getListOfReactionGlyphs()[i].getY() == right.getListOfReactionGlyphs()[i].getY());
    }
}

}

TEST_CASE("autolayout json defaults", "[copasi][layout]")
{
  CAutolayoutOptions options;

  REQUIRE(CAutolayout::readOptions("", options));
  REQUIRE(options.idScheme == "name");
  REQUIRE(options.maxIterations == 1000);
  REQUIRE(options.tolerance == 1e-9);
  REQUIRE(options.hasSeed == false);
  REQUIRE(options.hasRenderStyle == false);
  REQUIRE(options.hasCompartments == false);
  REQUIRE(options.hasReactions == false);
  REQUIRE(options.hasSpecies == false);
  REQUIRE(options.hasSideSpecies == false);

  REQUIRE(CAutolayout::readOptions("{}", options));
  REQUIRE(options.idScheme == "name");
  REQUIRE(options.maxIterations == 1000);
  REQUIRE(options.tolerance == 1e-9);
  REQUIRE(options.hasSeed == false);
}

TEST_CASE("autolayout json rejects invalid documents", "[copasi][layout]")
{
  CAutolayoutOptions options;

  REQUIRE_FALSE(CAutolayout::readOptions("[]", options));
  REQUIRE_FALSE(CAutolayout::readOptions("not json", options));
  REQUIRE_FALSE(CAutolayout::readOptions("{\"id_scheme\":\"compartment\"}", options));
  REQUIRE_FALSE(CAutolayout::readOptions("{\"max_iterations\":-1}", options));
  REQUIRE_FALSE(CAutolayout::readOptions("{\"tolerance\":-1}", options));
  REQUIRE_FALSE(CAutolayout::readOptions("{\"parameters\":{\"nope\":1}}", options));
  REQUIRE_FALSE(CAutolayout::readOptions("{\"parameters\":{\"repulsion\":1}}", options));
}

TEST_CASE("autolayout json keeps a zero seed and partial geometry", "[copasi][layout]")
{
  CAutolayoutOptions options;
  const char* json =
    "{"
    "  \"seed\": 0,"
    "  \"parameters\": {\"edge length\": 70},"
    "  \"geometry\": {"
    "    \"species\": {"
    "      \"A\": {\"position\": {\"x\": 10, \"y\": 20, \"z\": 1}}"
    "    },"
    "    \"compartments\": {"
    "      \"cytosol\": {\"dimensions\": {\"width\": 500}}"
    "    }"
    "  }"
    "}";

  REQUIRE(CAutolayout::readOptions(json, options));
  REQUIRE(options.hasSeed);
  REQUIRE(options.seed == 0);
  REQUIRE(options.parameters.at("edge length") == 70);

  const CAutolayoutGlyphGeometry& species = options.speciesGeometry.at("A");
  REQUIRE(species.hasPosition);
  REQUIRE_FALSE(species.hasDimensions);
  REQUIRE(species.x.present);
  REQUIRE(species.x.value == 10);
  REQUIRE(species.y.present);
  REQUIRE(species.y.value == 20);
  REQUIRE(species.z.present);
  REQUIRE(species.z.value == 1);
  REQUIRE_FALSE(species.width.present);

  const CAutolayoutGlyphGeometry& compartment = options.compartmentGeometry.at("cytosol");
  REQUIRE_FALSE(compartment.hasPosition);
  REQUIRE(compartment.hasDimensions);
  REQUIRE(compartment.width.present);
  REQUIRE(compartment.width.value == 500);
  REQUIRE_FALSE(compartment.height.present);
  REQUIRE_FALSE(compartment.depth.present);
}

TEST_CASE("createAutolayout of the whole model", "[copasi][layout]")
{
  auto* dm = CRootContainer::addDatamodel();
  CModel* model = buildTwoSpeciesModel(dm);
  const size_t before = dm->getListOfLayouts()->size();

  CAutolayoutOptions options;
  REQUIRE(CAutolayout::readOptions("{}", options));
  CLayout* layout = CAutolayout::create(*dm, options);

  REQUIRE(layout != nullptr);
  REQUIRE(dm->getListOfLayouts()->size() == before + 1);
  REQUIRE(&(*dm->getListOfLayouts())[dm->getListOfLayouts()->size() - 1] == layout);
  REQUIRE(layout->getListOfCompartmentGlyphs().size() == model->getCompartments().size());
  REQUIRE(layout->getListOfMetaboliteGlyphs().size() == model->getMetabolites().size());
  REQUIRE(layout->getListOfReactionGlyphs().size() == model->getReactions().size());

  CRootContainer::removeDatamodel(dm);
}

TEST_CASE("datamodel and model createAutolayout", "[copasi][layout]")
{
  auto* dm = CRootContainer::addDatamodel();
  CModel* model = buildTwoSpeciesModel(dm);
  const size_t before = dm->getListOfLayouts()->size();

  CLayout* fromDataModel = dm->createAutolayout("{}");
  REQUIRE(fromDataModel != nullptr);
  REQUIRE(dm->getListOfLayouts()->size() == before + 1);

  CLayout* fromModel = model->createAutolayout("{\"seed\":1,\"max_iterations\":2}");
  REQUIRE(fromModel != nullptr);
  REQUIRE(fromModel != fromDataModel);
  REQUIRE(dm->getListOfLayouts()->size() == before + 2);

  REQUIRE(dm->createAutolayout("{\"id_scheme\":\"compartment\"}") == nullptr);
  REQUIRE(dm->getListOfLayouts()->size() == before + 2);

  CRootContainer::removeDatamodel(dm);
}

TEST_CASE("createAutolayout honors seed 1 and seed 0", "[copasi][layout]")
{
  auto* dm = CRootContainer::addDatamodel();
  buildTwoSpeciesModel(dm);

  CAutolayoutOptions seeded;
  REQUIRE(CAutolayout::readOptions("{\"seed\":1,\"max_iterations\":5}", seeded));
  CLayout* first = CAutolayout::create(*dm, seeded);
  CLayout* second = CAutolayout::create(*dm, seeded);
  REQUIRE(first != nullptr);
  REQUIRE(second != nullptr);
  requireSamePositions(*first, *second);

  CAutolayoutOptions zero;
  REQUIRE(CAutolayout::readOptions("{\"seed\":0,\"max_iterations\":5}", zero));
  CLayout* zeroFirst = CAutolayout::create(*dm, zero);
  CLayout* zeroSecond = CAutolayout::create(*dm, zero);
  REQUIRE(zeroFirst != nullptr);
  REQUIRE(zeroSecond != nullptr);
  requireSamePositions(*zeroFirst, *zeroSecond);

  CRootContainer::removeDatamodel(dm);
}

const CLGraphicalObject* findGlyph(const CDataVector<CLMetabGlyph>& glyphs, const std::string& key)
{
  for (size_t i = 0; i < glyphs.size(); ++i)
    {
      if (glyphs[i].getModelObjectKey() == key)
        return &glyphs[i];
    }

  return nullptr;
}

TEST_CASE("autolayout partial geometry is stored when the solver is skipped", "[copasi][layout]")
{
  auto* dm = CRootContainer::addDatamodel();
  CModel* model = buildTwoSpeciesModel(dm);
  const std::string compartment = model->getCompartments()[0].getObjectName();
  const std::string speciesKey = model->getMetabolites()[0].getKey();

  CLayout* plain = dm->createAutolayout("{\"max_iterations\":0,\"seed\":1}");
  REQUIRE(plain != nullptr);
  const CLGraphicalObject* plainSpecies = findGlyph(plain->getListOfMetaboliteGlyphs(), speciesKey);
  REQUIRE(plainSpecies != nullptr);
  const double estimatedWidth = plainSpecies->getWidth();
  const double estimatedHeight = plainSpecies->getHeight();
  const double estimatedCompartmentHeight = plain->getListOfCompartmentGlyphs()[0].getHeight();

  std::string json = std::string("{\"max_iterations\":0,\"seed\":1,\"geometry\":{")
                     + "\"species\":{\"A\":{\"position\":{\"x\":10,\"y\":20,\"z\":3}}},"
                     + "\"compartments\":{\"" + compartment + "\":{\"dimensions\":{\"width\":500}}}"
                     + "}}";

  CLayout* placed = dm->createAutolayout(json);
  REQUIRE(placed != nullptr);
  const CLGraphicalObject* species = findGlyph(placed->getListOfMetaboliteGlyphs(), speciesKey);
  REQUIRE(species != nullptr);
  REQUIRE(species->getX() == 10);
  REQUIRE(species->getY() == 20);
  REQUIRE(species->getPosition().getZ() == 3);
  REQUIRE(species->getWidth() == estimatedWidth);
  REQUIRE(species->getHeight() == estimatedHeight);

  const CLCompartmentGlyph& compartmentGlyph = placed->getListOfCompartmentGlyphs()[0];
  REQUIRE(compartmentGlyph.getWidth() == 500);
  REQUIRE(compartmentGlyph.getHeight() == estimatedCompartmentHeight);

  bool foundText = false;

  for (size_t i = 0; i < placed->getListOfTextGlyphs().size(); ++i)
    {
      if (placed->getListOfTextGlyphs()[i].getModelObjectKey() != speciesKey)
        continue;

      foundText = true;
      REQUIRE(placed->getListOfTextGlyphs()[i].getX() == species->getX() + 2);
      REQUIRE(placed->getListOfTextGlyphs()[i].getY() == species->getY() + 2);
    }

  REQUIRE(foundText);

  CRootContainer::removeDatamodel(dm);
}

TEST_CASE("applyAutolayout moves glyphs and restores them when parameters are invalid", "[copasi][layout]")
{
  auto* dm = CRootContainer::addDatamodel();
  buildTwoSpeciesModel(dm);
  CLayout* layout = dm->createAutolayout("{\"max_iterations\":0,\"seed\":1}");
  REQUIRE(layout != nullptr);
  const double before = layout->getListOfMetaboliteGlyphs()[0].getX();

  REQUIRE(layout->applyAutolayout("{\"max_iterations\":30}"));
  REQUIRE(layout->getListOfMetaboliteGlyphs()[0].getX() != before);

  const double solved = layout->getListOfMetaboliteGlyphs()[0].getX();
  REQUIRE_FALSE(layout->applyAutolayout("{\"parameters\":{\"repulsion\":100000000}}"));
  REQUIRE(layout->getListOfMetaboliteGlyphs()[0].getX() == solved);

  REQUIRE(layout->applyAutolayout("{\"max_iterations\":0,\"geometry\":{\"species\":{\"A\":{\"position\":{\"x\":4,\"y\":5}}}}}"));
  const CLGraphicalObject* species = findGlyph(layout->getListOfMetaboliteGlyphs(), dm->getModel()->getMetabolites()[0].getKey());
  REQUIRE(species != nullptr);
  REQUIRE(species->getX() == 4);
  REQUIRE(species->getY() == 5);

  CRootContainer::removeDatamodel(dm);
}

TEST_CASE("randomize leaves locked species and reaction glyphs in place", "[copasi][layout]")
{
  auto* dm = CRootContainer::addDatamodel();
  buildTwoSpeciesModel(dm);
  CLayout* layout = dm->createAutolayout("{\"max_iterations\":0,\"seed\":1}");
  REQUIRE(layout != nullptr);
  REQUIRE(layout->getListOfMetaboliteGlyphs().size() == 2);
  REQUIRE(layout->getListOfReactionGlyphs().size() == 1);

  CLMetabGlyph& lockedSpecies = layout->getListOfMetaboliteGlyphs()[0];
  CLMetabGlyph& freeSpecies = layout->getListOfMetaboliteGlyphs()[1];
  CLReactionGlyph& lockedReaction = layout->getListOfReactionGlyphs()[0];
  lockedSpecies.setLocked(true);
  lockedReaction.setLocked(true);

  const CLBoundingBox speciesBefore = lockedSpecies.getBoundingBox();
  const CLBoundingBox reactionBefore = lockedReaction.getBoundingBox();
  const CLPoint freeBefore = freeSpecies.getPosition();

  std::mt19937_64 engine(7);
  std::uniform_real_distribution<double> unit(0.0, 1.0);
  CCopasiSpringLayout::Parameters parameters;
  CCopasiSpringLayout view(layout, &parameters);
  view.randomize([&]() {return unit(engine);});

  REQUIRE(lockedSpecies.getPosition() == speciesBefore.getPosition());
  REQUIRE(lockedSpecies.getWidth() == speciesBefore.getDimensions().getWidth());
  REQUIRE(lockedSpecies.getHeight() == speciesBefore.getDimensions().getHeight());
  REQUIRE(lockedReaction.getPosition() == reactionBefore.getPosition());
  REQUIRE(lockedReaction.getWidth() == reactionBefore.getDimensions().getWidth());
  REQUIRE(lockedReaction.getHeight() == reactionBefore.getDimensions().getHeight());
  REQUIRE_FALSE(freeSpecies.getPosition() == freeBefore);

  CRootContainer::removeDatamodel(dm);
}

TEST_CASE("autolayout json reads locked", "[copasi][layout]")
{
  CAutolayoutOptions options;
  const char* json =
    "{\"geometry\":{"
    "  \"species\":{"
    "    \"A\":{\"locked\":true},"
    "    \"B\":{\"position\":{\"x\":1,\"y\":2},\"locked\":false}"
    "  },"
    "  \"reactions\":{\"R1\":{\"position\":{\"x\":3,\"y\":4}}}"
    "}}";

  REQUIRE(CAutolayout::readOptions(json, options));

  const CAutolayoutGlyphGeometry& lockedOnly = options.speciesGeometry.at("A");
  REQUIRE(lockedOnly.hasLocked);
  REQUIRE(lockedOnly.locked);
  REQUIRE_FALSE(lockedOnly.hasPosition);
  REQUIRE_FALSE(lockedOnly.hasDimensions);

  const CAutolayoutGlyphGeometry& unlocked = options.speciesGeometry.at("B");
  REQUIRE(unlocked.hasLocked);
  REQUIRE_FALSE(unlocked.locked);
  REQUIRE(unlocked.hasPosition);

  REQUIRE_FALSE(options.reactionGeometry.at("R1").hasLocked);

  CAutolayoutOptions rejected;
  REQUIRE_FALSE(CAutolayout::readOptions("{\"geometry\":{\"species\":{\"A\":{\"locked\":\"yes\"}}}}", rejected));
  REQUIRE_FALSE(CAutolayout::readOptions("{\"geometry\":{\"reactions\":{\"R1\":{\"locked\":1}}}}", rejected));
}

TEST_CASE("createAutolayout keeps a locked species at its position", "[copasi][layout]")
{
  auto* dm = CRootContainer::addDatamodel();
  CModel* model = buildTwoSpeciesModel(dm);
  const std::string lockedKey = model->getMetabolites()[0].getKey();
  const std::string freeKey = model->getMetabolites()[1].getKey();
  const std::string geometry =
    "\"geometry\":{\"species\":{\"A\":{\"position\":{\"x\":10,\"y\":20},\"locked\":true}}}";

  CLayout* start = dm->createAutolayout("{\"max_iterations\":0,\"seed\":1," + geometry + "}");
  REQUIRE(start != nullptr);
  CLayout* solved = dm->createAutolayout("{\"max_iterations\":200,\"seed\":1," + geometry + "}");
  REQUIRE(solved != nullptr);

  const CLGraphicalObject* locked = findGlyph(solved->getListOfMetaboliteGlyphs(), lockedKey);
  REQUIRE(locked != nullptr);
  REQUIRE(locked->isLocked());
  REQUIRE(locked->getX() == 10);
  REQUIRE(locked->getY() == 20);

  const CLGraphicalObject* freeStart = findGlyph(start->getListOfMetaboliteGlyphs(), freeKey);
  const CLGraphicalObject* freeSolved = findGlyph(solved->getListOfMetaboliteGlyphs(), freeKey);
  REQUIRE(freeStart != nullptr);
  REQUIRE(freeSolved != nullptr);
  REQUIRE_FALSE(freeSolved->isLocked());
  REQUIRE_FALSE(solved->getListOfReactionGlyphs()[0].isLocked());
  REQUIRE_FALSE(solved->getListOfCompartmentGlyphs()[0].isLocked());
  REQUIRE_FALSE(freeSolved->getPosition() == freeStart->getPosition());

  CRootContainer::removeDatamodel(dm);
}

TEST_CASE("createAutolayout with everything locked skips the solver", "[copasi][layout]")
{
  auto* dm = CRootContainer::addDatamodel();
  buildTwoSpeciesModel(dm);
  const std::string geometry =
    "\"geometry\":{"
    "\"species\":{\"A\":{\"locked\":true},\"B\":{\"locked\":true}},"
    "\"reactions\":{\"R1\":{\"locked\":true}}}";

  CLayout* start = dm->createAutolayout("{\"max_iterations\":0,\"seed\":1," + geometry + "}");
  REQUIRE(start != nullptr);
  CLayout* solved = dm->createAutolayout("{\"max_iterations\":200,\"seed\":1," + geometry + "}");
  REQUIRE(solved != nullptr);

  requireSamePositions(*start, *solved);
  REQUIRE(solved->getListOfMetaboliteGlyphs()[0].isLocked());
  REQUIRE(solved->getListOfMetaboliteGlyphs()[1].isLocked());
  REQUIRE(solved->getListOfReactionGlyphs()[0].isLocked());

  CRootContainer::removeDatamodel(dm);
}

TEST_CASE("applyAutolayout keeps locked glyphs where they start", "[copasi][layout]")
{
  auto* dm = CRootContainer::addDatamodel();
  CModel* model = buildTwoSpeciesModel(dm);
  const std::string lockedKey = model->getMetabolites()[0].getKey();
  CLayout* layout = dm->createAutolayout("{\"max_iterations\":0,\"seed\":1}");
  REQUIRE(layout != nullptr);

  const CLGraphicalObject* species = findGlyph(layout->getListOfMetaboliteGlyphs(), lockedKey);
  REQUIRE(species != nullptr);
  const CLReactionGlyph& reaction = layout->getListOfReactionGlyphs()[0];
  const CLPoint speciesBefore = species->getPosition();
  const CLPoint reactionBefore = reaction.getPosition();

  REQUIRE(layout->applyAutolayout(
            "{\"max_iterations\":200,\"geometry\":{"
            "\"species\":{\"A\":{\"locked\":true}},"
            "\"reactions\":{\"R1\":{\"locked\":true}}}}"));

  REQUIRE(species->isLocked());
  REQUIRE(reaction.isLocked());
  REQUIRE(species->getPosition() == speciesBefore);
  REQUIRE(reaction.getPosition() == reactionBefore);

  CRootContainer::removeDatamodel(dm);
}

TEST_CASE("applyAutolayout unlocks only the glyphs it names", "[copasi][layout]")
{
  auto* dm = CRootContainer::addDatamodel();
  CModel* model = buildTwoSpeciesModel(dm);
  const std::string keyA = model->getMetabolites()[0].getKey();
  const std::string keyB = model->getMetabolites()[1].getKey();
  CLayout* layout = dm->createAutolayout(
                      "{\"max_iterations\":0,\"seed\":1,\"geometry\":{\"species\":{"
                      "\"A\":{\"locked\":true},\"B\":{\"locked\":true}}}}");
  REQUIRE(layout != nullptr);

  const CLGraphicalObject* speciesA = findGlyph(layout->getListOfMetaboliteGlyphs(), keyA);
  const CLGraphicalObject* speciesB = findGlyph(layout->getListOfMetaboliteGlyphs(), keyB);
  REQUIRE(speciesA != nullptr);
  REQUIRE(speciesB != nullptr);
  REQUIRE(speciesA->isLocked());
  REQUIRE(speciesB->isLocked());

  REQUIRE(layout->applyAutolayout(
            "{\"max_iterations\":0,\"geometry\":{\"species\":{\"A\":{\"locked\":false}}}}"));
  REQUIRE_FALSE(speciesA->isLocked());
  REQUIRE(speciesB->isLocked());

  CRootContainer::removeDatamodel(dm);
}

TEST_CASE("failed applyAutolayout leaves lock flags unchanged", "[copasi][layout]")
{
  auto* dm = CRootContainer::addDatamodel();
  CModel* model = buildTwoSpeciesModel(dm);
  const std::string keyA = model->getMetabolites()[0].getKey();
  const std::string keyB = model->getMetabolites()[1].getKey();
  CLayout* layout = dm->createAutolayout(
                      "{\"max_iterations\":0,\"seed\":1,\"geometry\":{\"species\":{\"A\":{\"locked\":true}}}}");
  REQUIRE(layout != nullptr);

  const CLGraphicalObject* speciesA = findGlyph(layout->getListOfMetaboliteGlyphs(), keyA);
  const CLGraphicalObject* speciesB = findGlyph(layout->getListOfMetaboliteGlyphs(), keyB);
  REQUIRE(speciesA != nullptr);
  REQUIRE(speciesB != nullptr);
  const CLPoint positionA = speciesA->getPosition();
  const CLPoint positionB = speciesB->getPosition();

  REQUIRE_FALSE(layout->applyAutolayout(
                  "{\"geometry\":{\"species\":{\"A\":{\"locked\":\"yes\"},\"B\":{\"locked\":true}}}}"));
  REQUIRE(speciesA->isLocked());
  REQUIRE_FALSE(speciesB->isLocked());
  REQUIRE(speciesA->getPosition() == positionA);
  REQUIRE(speciesB->getPosition() == positionB);

  REQUIRE_FALSE(layout->applyAutolayout(
                  "{\"parameters\":{\"repulsion\":100000000},"
                  "\"geometry\":{\"species\":{\"A\":{\"locked\":false},\"B\":{\"locked\":true}}}}"));
  REQUIRE(speciesA->isLocked());
  REQUIRE_FALSE(speciesB->isLocked());
  REQUIRE(speciesA->getPosition() == positionA);
  REQUIRE(speciesB->getPosition() == positionB);

  CRootContainer::removeDatamodel(dm);
}

TEST_CASE("autolayout keeps absolute coordinates and the json canvas", "[copasi][layout]")
{
  auto* dm = CRootContainer::addDatamodel();
  CModel* model = buildTwoSpeciesModel(dm);
  const std::string compartment = model->getCompartments()[0].getObjectName();
  const std::string lockedKey = model->getMetabolites()[0].getKey();
  const std::string body =
    "\"seed\":1,\"dimensions\":{\"width\":800,\"height\":1000},\"geometry\":{"
    "\"compartments\":{\"" + compartment + "\":{\"position\":{\"x\":100,\"y\":0}}},"
    "\"species\":{\"A\":{\"position\":{\"x\":300,\"y\":60},\"locked\":true}}}";

  CLayout* start = dm->createAutolayout("{\"max_iterations\":0," + body + "}");
  REQUIRE(start != nullptr);
  const CLGraphicalObject* startSpecies = findGlyph(start->getListOfMetaboliteGlyphs(), lockedKey);
  REQUIRE(startSpecies != nullptr);
  REQUIRE(startSpecies->getX() == 300);
  REQUIRE(startSpecies->getY() == 60);
  REQUIRE(start->getListOfCompartmentGlyphs()[0].getX() == 100);
  REQUIRE(start->getDimensions().getWidth() == 800);
  REQUIRE(start->getDimensions().getHeight() == 1000);

  CLayout* solved = dm->createAutolayout("{\"max_iterations\":200," + body + "}");
  REQUIRE(solved != nullptr);
  const CLGraphicalObject* solvedSpecies = findGlyph(solved->getListOfMetaboliteGlyphs(), lockedKey);
  REQUIRE(solvedSpecies != nullptr);
  REQUIRE(solvedSpecies->getX() == 300);
  REQUIRE(solvedSpecies->getY() == 60);
  REQUIRE(solved->getDimensions().getWidth() == 800);
  REQUIRE(solved->getDimensions().getHeight() == 1000);

  REQUIRE(solved->applyAutolayout("{\"max_iterations\":200}"));
  REQUIRE(solvedSpecies->getX() == 300);
  REQUIRE(solvedSpecies->getY() == 60);

  CRootContainer::removeDatamodel(dm);
}

TEST_CASE("autolayout canvas reaches the far edge of the glyphs without dimensions", "[copasi][layout]")
{
  auto* dm = CRootContainer::addDatamodel();
  CModel* model = buildTwoSpeciesModel(dm);
  const std::string compartment = model->getCompartments()[0].getObjectName();

  CLayout* layout = dm->createAutolayout(
                      "{\"max_iterations\":50,\"seed\":1,\"geometry\":{\"compartments\":{\""
                      + compartment + "\":{\"position\":{\"x\":100,\"y\":40}}}}}");
  REQUIRE(layout != nullptr);

  CLBoundingBox box = layout->calculateBoundingBox();
  REQUIRE(box.getPosition().getX() > 0);
  REQUIRE(layout->getDimensions().getWidth() == box.getPosition().getX() + box.getDimensions().getWidth());
  REQUIRE(layout->getDimensions().getHeight() == box.getPosition().getY() + box.getDimensions().getHeight());

  REQUIRE(layout->applyAutolayout("{\"max_iterations\":50}"));
  box = layout->calculateBoundingBox();
  REQUIRE(layout->getDimensions().getWidth() == box.getPosition().getX() + box.getDimensions().getWidth());
  REQUIRE(layout->getDimensions().getHeight() == box.getPosition().getY() + box.getDimensions().getHeight());

  CRootContainer::removeDatamodel(dm);
}

TEST_CASE("createAutolayout builds glyphs in model order", "[copasi][layout]")
{
  auto* dm = CRootContainer::addDatamodel();
  REQUIRE(dm->newModel(NULL, true));
  CModel* model = dm->getModel();

  if (model->getCompartments().size() == 0)
    model->createCompartment("compartment");

  REQUIRE(model->createCompartment("second") != nullptr);
  const std::string compartment = model->getCompartments()[0].getObjectName();

  REQUIRE(model->createMetabolite("A", compartment) != nullptr);
  REQUIRE(model->createMetabolite("B", compartment) != nullptr);
  REQUIRE(model->createMetabolite("C", "second") != nullptr);
  REQUIRE(model->createReaction("R1")->setReactionScheme("A -> B"));
  REQUIRE(model->createReaction("R2")->setReactionScheme("B -> C"));
  REQUIRE(model->createReaction("R3")->setReactionScheme("C -> A"));

  // createLayout receives pointer-ordered sets. Put each model list in
  // descending address order, so building in set order cannot match it.
  reverseAddressOrder(model->getMetabolites());
  reverseAddressOrder(model->getReactions());
  reverseAddressOrder(model->getCompartments());
  model->compileIfNecessary(NULL);

  REQUIRE(&model->getMetabolites()[0] > &model->getMetabolites()[1]);
  REQUIRE(&model->getReactions()[0] > &model->getReactions()[1]);
  REQUIRE(&model->getCompartments()[0] > &model->getCompartments()[1]);

  CLayout* layout = dm->createAutolayout("{\"max_iterations\":0,\"seed\":1}");
  REQUIRE(layout != nullptr);

  REQUIRE(layout->getListOfMetaboliteGlyphs().size() == model->getMetabolites().size());

  for (size_t i = 0; i < model->getMetabolites().size(); ++i)
    REQUIRE(layout->getListOfMetaboliteGlyphs()[i].getModelObjectKey() == model->getMetabolites()[i].getKey());

  REQUIRE(layout->getListOfReactionGlyphs().size() == model->getReactions().size());

  for (size_t i = 0; i < model->getReactions().size(); ++i)
    REQUIRE(layout->getListOfReactionGlyphs()[i].getModelObjectKey() == model->getReactions()[i].getKey());

  REQUIRE(layout->getListOfCompartmentGlyphs().size() == model->getCompartments().size());

  for (size_t i = 0; i < model->getCompartments().size(); ++i)
    REQUIRE(layout->getListOfCompartmentGlyphs()[i].getModelObjectKey() == model->getCompartments()[i].getKey());

  CRootContainer::removeDatamodel(dm);
}

TEST_CASE("createLayout builds glyphs in the order of its vectors", "[copasi][layout]")
{
  auto* dm = CRootContainer::addDatamodel();
  CModel* model = buildTwoSpeciesModel(dm);
  const CMetab* a = &model->getMetabolites()[0];
  const CMetab* b = &model->getMetabolites()[1];
  const CReaction* r = &model->getReactions()[0];
  const CCompartment* c = &model->getCompartments()[0];

  CCopasiSpringLayout::Parameters parameters;
  CLayout* layout = CCopasiSpringLayout::createLayout(dm,
                                                      std::vector<const CCompartment*> {c},
                                                      std::vector<const CReaction*> {r},
                                                      std::vector<const CMetab*> {b, a},
                                                      std::vector<const CMetab*>(),
                                                      &parameters);
  REQUIRE(layout != nullptr);
  REQUIRE(layout->getListOfMetaboliteGlyphs().size() == 2);
  REQUIRE(layout->getListOfMetaboliteGlyphs()[0].getModelObjectKey() == b->getKey());
  REQUIRE(layout->getListOfMetaboliteGlyphs()[1].getModelObjectKey() == a->getKey());
  delete layout;

  CLayout* fromJson = dm->createAutolayout("{\"max_iterations\":0,\"seed\":1,\"species\":[\"B\",\"A\"]}");
  REQUIRE(fromJson != nullptr);
  REQUIRE(fromJson->getListOfMetaboliteGlyphs().size() == 2);
  REQUIRE(fromJson->getListOfMetaboliteGlyphs()[0].getModelObjectKey() == b->getKey());
  REQUIRE(fromJson->getListOfMetaboliteGlyphs()[1].getModelObjectKey() == a->getKey());

  CRootContainer::removeDatamodel(dm);
}

TEST_CASE("autolayout skips unknown names and suffixes duplicate layout names", "[copasi][layout]")
{
  auto* dm = CRootContainer::addDatamodel();
  CModel* model = buildTwoSpeciesModel(dm);
  CCopasiMessage::clearDeque();

  CLayout* layout = dm->createAutolayout("{\"max_iterations\":0,\"species\":[\"A\",\"missing\"],\"reactions\":[]}");
  REQUIRE(layout != nullptr);
  REQUIRE(findGlyph(layout->getListOfMetaboliteGlyphs(), model->getMetabolites()[0].getKey()) != nullptr);
  REQUIRE(findGlyph(layout->getListOfMetaboliteGlyphs(), model->getMetabolites()[1].getKey()) == nullptr);
  REQUIRE(CCopasiMessage::getAllMessageText().find("missing") != std::string::npos);

  CLayout* first = dm->createAutolayout("{\"name\":\"pathway\",\"max_iterations\":0}");
  CLayout* second = dm->createAutolayout("{\"name\":\"pathway\",\"max_iterations\":0}");
  REQUIRE(first != nullptr);
  REQUIRE(second != nullptr);
  REQUIRE(first->getObjectName() == "pathway");
  REQUIRE(second->getObjectName() == "pathway 1");

  const size_t before = dm->getListOfLayouts()->size();
  REQUIRE(dm->createAutolayout("{\"species\":[],\"reactions\":[]}") == nullptr);
  REQUIRE(dm->getListOfLayouts()->size() == before);

  CRootContainer::removeDatamodel(dm);
}

TEST_CASE("autolayout id scheme and render style", "[copasi][layout]")
{
  auto* dm = CRootContainer::addDatamodel();
  CModel* model = buildTwoSpeciesModel(dm);
  model->getMetabolites()[0].setSBMLId("species_A");

  CLayout* byId = dm->createAutolayout("{\"id_scheme\":\"sbml_id\",\"max_iterations\":0,\"species\":[\"species_A\"],\"reactions\":[]}");
  REQUIRE(byId != nullptr);
  REQUIRE(findGlyph(byId->getListOfMetaboliteGlyphs(), model->getMetabolites()[0].getKey()) != nullptr);
  REQUIRE(findGlyph(byId->getListOfMetaboliteGlyphs(), model->getMetabolites()[1].getKey()) == nullptr);

  const size_t renderCount = dm->getListOfLayouts()->getListOfGlobalRenderInformationObjects().size();
  const size_t layoutCount = dm->getListOfLayouts()->size();
  REQUIRE(dm->createAutolayout("{\"id_scheme\":\"compartment\"}") == nullptr);
  REQUIRE(dm->getListOfLayouts()->size() == layoutCount);
  REQUIRE(dm->getListOfLayouts()->getListOfGlobalRenderInformationObjects().size() == renderCount);

  CLayout* styled = dm->createAutolayout("{\"max_iterations\":0,\"render_style\":\"SBGN_default\"}");
  REQUIRE(styled != nullptr);
  REQUIRE_FALSE(styled->getLastUsedRenderInformation().empty());

  bool foundSbgn = false;
  CDataVector<CLGlobalRenderInformation>& styles = dm->getListOfLayouts()->getListOfGlobalRenderInformationObjects();

  for (size_t i = 0; i < styles.size(); ++i)
    {
      if (styles[i].getKey() == styled->getLastUsedRenderInformation())
        {
          foundSbgn = styles[i].getName() == "SBGN Default style";
        }
    }

  REQUIRE(foundSbgn);

  const size_t afterStyle = styles.size();
  CLayout* unstyled = dm->createAutolayout("{\"max_iterations\":0,\"render_style\":\"no-such-style\"}");
  REQUIRE(unstyled != nullptr);
  REQUIRE(unstyled->getLastUsedRenderInformation().empty());
  REQUIRE(dm->getListOfLayouts()->getListOfGlobalRenderInformationObjects().size() == afterStyle);

  CRootContainer::removeDatamodel(dm);
}
