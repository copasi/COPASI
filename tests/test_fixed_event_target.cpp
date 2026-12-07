#include "catch.hpp"
#include <copasi/CopasiTypes.h>
#include <copasi/timesens/CTimeSensTask.h>

extern std::string getTestFile(const std::string & fileName);

TEST_CASE("A delayed assignment to a fixed event target needs no integration roots", "[events][fixed-target]")
{
  auto * dm = CRootContainer::addDatamodel();
  REQUIRE(dm->importSBML(getTestFile("test-data/fixed-event-target.xml"), NULL));

  auto check = [&](auto & task, CTaskEnum::Method method)
  {
    REQUIRE(task.setMethodType(method));
    auto & problem = dynamic_cast<CTrajectoryProblem &>(*task.getProblem());
    problem.setDuration(2.0);
    problem.setStepNumber(4);
    problem.setTimeSeriesRequested(true);
    problem.setOutputEvent(false);
    REQUIRE(task.initialize(CCopasiTask::ONLY_TIME_SERIES, dm, NULL));
    REQUIRE(task.process(true));

    const auto & series = task.getTimeSeries();
    REQUIRE(series.getRecordedSteps() == 5);
    REQUIRE(series.getTitle(0) == "Time");
    REQUIRE(series.getTitle(1) == "A");
    for (size_t i = 0; i < series.getRecordedSteps(); ++i)
      {
        CHECK(series.getData(i, 0) == 0.5 * i);
        CHECK(series.getData(i, 1) == (i < 2 ? 0.0 : 1.0));
      }
    REQUIRE(task.restore());
  };

  SECTION("LSODA")
    {
      check(dynamic_cast<CTrajectoryTask &>((*dm->getTaskList())["Time-Course"]), CTaskEnum::Method::deterministic);
    }
  SECTION("Time-course sensitivities")
    {
      check(dynamic_cast<CTimeSensTask &>((*dm->getTaskList())["Time-Course Sensitivities"]), CTaskEnum::Method::timeSensLsoda);
    }
  SECTION("Stochastic direct method")
    {
      check(dynamic_cast<CTrajectoryTask &>((*dm->getTaskList())["Time-Course"]), CTaskEnum::Method::directMethod);
    }
  CRootContainer::removeDatamodel(dm);
}
