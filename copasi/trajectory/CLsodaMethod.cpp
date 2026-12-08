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

// Copyright (C) 2002 - 2007 by Pedro Mendes, Virginia Tech Intellectual
// Properties, Inc. and EML Research, gGmbH.
// All rights reserved.

#include "copasi/copasi.h"

#include "CLsodaMethod.h"
#include "CTrajectoryProblem.h"

#include "copasi/CopasiDataModel/CDataModel.h"
#include "copasi/core/CRootContainer.h"
#include "copasi/math/CMathContainer.h"
#include "copasi/model/CModel.h"
#include "copasi/model/CState.h"

// Uncomment this line below to get numeric debug print out.
// #define DEBUG_NUMERICS 1

// Uncomment this line below to get processing flow output.
// #define DEBUG_FLOW 1

CLsodaMethod::CLsodaMethod(const CDataContainer * pParent,
                           const CTaskEnum::Method & methodType,
                           const CTaskEnum::Task & taskType):
  CTrajectoryMethod(pParent, methodType, taskType),
  mpRelativeTolerance(NULL),
  mpAbsoluteTolerance(NULL),
  mpMaxInternalSteps(NULL),
  mpMaxInternalStepSize(NULL),
  mData(),
  mpY(NULL),
  mpYdot(NULL),
  mNumRoots(0),
  mTime(),
  mLsodaStatus(1),
  mLastSuccessState(),
  mLastRootState(),
  mAtol(),
  mpAtol(NULL),
  mErrorMsg(),
  mLSODA(),
  mLSODAR(),
  mTask(),
  mDWork(),
  mIWork(),
  mJType(),
  mRootMask(),
  mUseExternalRootFinder(false),
  mRootMasking(RootMask::DISCRETE),
  mTargetTime(),
  mIntegrationScale(0.0),
  mRootCounter(0),
  mPeekAheadMode(false)
{
  assert((void *) &mData == (void *) &mData.dim);

  mData.pMethod = this;
  initializeParameter();
}

CLsodaMethod::CLsodaMethod(const CLsodaMethod & src,
                           const CDataContainer * pParent):
  CTrajectoryMethod(src, pParent),
  mpRelativeTolerance(NULL),
  mpAbsoluteTolerance(NULL),
  mpMaxInternalSteps(NULL),
  mpMaxInternalStepSize(NULL),
  mData(src.mData),
  mpY(NULL),
  mpYdot(NULL),
  mNumRoots(src.mNumRoots),
  mTime(src.mTime),
  mLsodaStatus(src.mLsodaStatus),
  mLastSuccessState(src.mLastSuccessState),
  mLastRootState(src.mLastRootState),
  mAtol(src.mAtol),
  mpAtol(NULL),
  mErrorMsg(src.mErrorMsg.str()),
  mLSODA(),
  mLSODAR(),
  mTask(src.mTask),
  mDWork(src.mDWork),
  mIWork(src.mIWork),
  mJType(src.mJType),
  mRootMask(src.mRootMask),
  mUseExternalRootFinder(src.mUseExternalRootFinder),
  mRootMasking(src.mRootMasking),
  mTargetTime(src.mTargetTime),
  mIntegrationScale(src.mIntegrationScale),
  mRootCounter(src.mRootCounter),
  mPeekAheadMode(src.mPeekAheadMode)
{
  assert((void *) &mData == (void *) &mData.dim);

  mData.pMethod = this;
  initializeParameter();
}

CLsodaMethod::~CLsodaMethod()
{}

void CLsodaMethod::initializeParameter()
{
  CCopasiParameter *pParm;

  mpReducedModel = assertParameter("Integrate Reduced Model", CCopasiParameter::Type::BOOL, (bool) false);
  mpRelativeTolerance = assertParameter("Relative Tolerance", CCopasiParameter::Type::UDOUBLE, (C_FLOAT64) 1.0e-6);
  mpAbsoluteTolerance = assertParameter("Absolute Tolerance", CCopasiParameter::Type::UDOUBLE, (C_FLOAT64) 1.0e-12);
  mpMaxInternalSteps = assertParameter("Max Internal Steps", CCopasiParameter::Type::UINT, (unsigned C_INT32) 100000);
  mpMaxInternalStepSize = assertParameter("Max Internal Step Size", CCopasiParameter::Type::UDOUBLE, (C_FLOAT64) 0.0);

  // Check whether we have a method with the old parameter names
  if ((pParm = getParameter("LSODA.RelativeTolerance")) != NULL)
    {
      *mpRelativeTolerance = pParm->getValue< C_FLOAT64 >();
      removeParameter("LSODA.RelativeTolerance");

      if ((pParm = getParameter("LSODA.AbsoluteTolerance")) != NULL)
        {
          *mpAbsoluteTolerance = pParm->getValue< C_FLOAT64 >();
          removeParameter("LSODA.AbsoluteTolerance");
        }

      if ((pParm = getParameter("LSODA.AdamsMaxOrder")) != NULL)
        {
          removeParameter("LSODA.AdamsMaxOrder");
        }

      if ((pParm = getParameter("LSODA.BDFMaxOrder")) != NULL)
        {
          removeParameter("LSODA.BDFMaxOrder");
        }

      if ((pParm = getParameter("LSODA.MaxStepsInternal")) != NULL)
        {
          *mpMaxInternalSteps = pParm->getValue< unsigned C_INT32 >();
          removeParameter("LSODA.MaxStepsInternal");
        }
    }

  // Check whether we have a method with "Use Default Absolute Tolerance"
  if ((pParm = getParameter("Use Default Absolute Tolerance")) != NULL)
    {
      C_FLOAT64 NewValue;

      if (pParm->getValue< bool >())
        {
          // The default
          NewValue = 1.e-12;
        }
      else
        {
          C_FLOAT64 OldValue = *mpAbsoluteTolerance;
          CDataModel* pDataModel = getObjectDataModel();
          assert(pDataModel != NULL);
          CModel * pModel = pDataModel->getModel();

          if (pModel == NULL)
            // The default
            NewValue = 1.e-12;
          else
            {
              const CDataVectorNS< CCompartment > & Compartment = pModel->getCompartments();
              size_t i, imax;
              C_FLOAT64 Volume = std::numeric_limits< C_FLOAT64 >::max();

              for (i = 0, imax = Compartment.size(); i < imax; i++)
                if (Compartment[i].getValue() < Volume)
                  Volume = Compartment[i].getValue();

              if (Volume == std::numeric_limits< C_FLOAT64 >::max())
                // The default
                NewValue = 1.e-12;
              else
                // Invert the scaling as best as we can
                NewValue = OldValue / (Volume * pModel->getQuantity2NumberFactor());
            }
        }

      *mpAbsoluteTolerance = NewValue;
      removeParameter("Use Default Absolute Tolerance");
    }

  // These parameters are no longer supported.
  removeParameter("Adams Max Order");
  removeParameter("BDF Max Order");
}

bool CLsodaMethod::elevateChildren()
{
  initializeParameter();
  return true;
}

// virtual
void CLsodaMethod::stateChange(const CMath::StateChange & change)
{
  if (change == CMath::eStateChange::FixedEventTarget)
    {
      // start() only initializes the root-finding snapshots when there are roots.
      if (mNumRoots == 0)
        return;

      // The only thing which changed are fixed event targets which do not effect the simulation
      // thus we can continue from the saved state after updating the fixed event targets;
      memcpy(mSavedState.ContainerState.array(), mContainerState.array(), mpContainer->getCountFixedEventTargets() * sizeof(C_FLOAT64));
      memcpy(mLastRootState.ContainerState.array(), mContainerState.array(), mpContainer->getCountFixedEventTargets() * sizeof(C_FLOAT64));
    }
  else if (change & (CMath::StateChange(CMath::eStateChange::State) | CMath::eStateChange::ContinuousSimulation | CMath::eStateChange::EventSimulation))
    {
      // We need to restart the integrator
      mLsodaStatus = 1;

      mTime = *mpContainerStateTime;
      mPeekAheadMode = false;
      mSavedState.Status = FAILURE;

      if (mNumRoots > 0 &&
          mTime == mLastRootState.ContainerState[mpContainer->getCountFixedEventTargets()])
        {
          mLastRootState.ContainerState = mContainerState;
        }
      else
        {
          mLastRootState.ContainerState = std::numeric_limits< C_FLOAT64 >::quiet_NaN();
        }

      mpContainer->updateSimulatedValues(*mpReducedModel);
      mRootMasking = RootMask::DISCRETE;
      mRootMask.setType(mRootMasking);
    }
}

CTrajectoryMethod::Status CLsodaMethod::step(const double & deltaT,
    const bool & final)
{
  if (mData.dim == 1 && mNumRoots == 0) //just do nothing if there are no variables except time
    {
      mTime += deltaT;
      *mpContainerStateTime = mTime;

      return NORMAL;
    }

  C_FLOAT64 StartTime = mTime;
  C_FLOAT64 EndTime = mTime + deltaT;

  mIntegrationScale = std::max(mIntegrationScale, std::max(fabs(StartTime), fabs(EndTime)));

  // Snap to the target time when the remaining gap is within floating-point
  // precision, avoiding a retry of a step that makes no time progress.
  if (mLsodaStatus == 1 &&
      !mPeekAheadMode &&
      EndTime < mTargetTime)
    {
      const C_FLOAT64 Scale = std::max(mIntegrationScale, fabs(mTargetTime));

      if (mTargetTime - EndTime <= 4.0 * std::numeric_limits< C_FLOAT64 >::epsilon() * Scale)
        EndTime = mTargetTime;
    }

  // DLSODAR refuses to start when |TOUT - T| < 2 * uround * max(|T|, |TOUT|).
  // Just advance. Still fail on mpMaxInternalSteps
  if (mLsodaStatus == 1)
    {
      const C_FLOAT64 Scale = std::max(fabs(StartTime), fabs(EndTime));

      if (fabs(EndTime - StartTime) < 2.0 * std::numeric_limits< C_FLOAT64 >::epsilon() * Scale)
        {
          if (mTargetTime == EndTime)
            {
              mRootCounter++;

              if (mRootCounter > *mpMaxInternalSteps)
                {
                  return FAILURE;
                }
            }

          mTime = EndTime;
          *mpContainerStateTime = mTime;
          mTargetTime = EndTime;

          return NORMAL;
        }
    }

  if (mTargetTime != EndTime)
    {
      // We have a new end time and reset the root counter.
      mTargetTime = EndTime;
      mRootCounter = 0;

      if (mTask == 5)
        {
          mDWork[0] = mTargetTime;
        }
    }
  else
    {
      // Peek-ahead commits this end, then rolls the work array back to the root.
      // TCRIT stays behind TOUT and DLSODAR rejects the restart. A repeated end
      // keeps the committed target, so put that target back into TCRIT.
      if (mTask == 5)
        {
          mDWork[0] = mTargetTime;
        }

      // We are called with the same end time which means a root has previously been
      // found. We increase the root counter and check whether the limit is reached.
      mRootCounter++;

      if (mRootCounter > *mpMaxInternalSteps)
        {
          return FAILURE;
        }
    }

  // DLSODAR only reports a sign change. A restart that sits exactly on a
  // threshold, with the derivative leaving it, never produces one: the
  // initial root check steps off zero and keeps the value from after the
  // threshold. Report that root before the integrator starts.
  if (mLsodaStatus == 1 &&
      !mPeekAheadMode &&
      rootsLeavingThreshold())
    {
      saveState(mLastRootState, ROOT);
      return ROOT;
    }

  C_INT ITOL = 2; // mRtol scalar, mAtol vector
  C_INT one = 1;
  C_INT DSize = (C_INT) mDWork.size();
  C_INT ISize = (C_INT) mIWork.size();

  // The return status of the integrator.
  Status Status = NORMAL;

  mLastSuccessState = mContainerState;

  if (mNumRoots > 0)
    {
      if (mSavedState.Status != FAILURE)
        {
          const C_FLOAT64 & SavedTime = mSavedState.ContainerState[mpContainer->getCountFixedEventTargets()];

          if (StartTime < SavedTime && SavedTime <= mTargetTime)
            {
              resetState(mSavedState);
              mpContainer->updateSimulatedValues(*mpReducedModel);
              mpContainer->updateRootValues(*mpReducedModel);

              if (mTask == 5)
                {
                  mDWork[0] = mTargetTime;
                }
            }
          else
            {
              mSavedState.Status = FAILURE;
            }
        }

      if (mLsodaStatus != 3
          && mTime != mTargetTime)
        {
          // A root can be reported from inside a step whose mesh point is
          // already past a delayed event. Presenting that event time as
          // TCRIT makes DLSODAR reject the call. Interpolate when the time
          // lies in the last step, and restart when it lies behind that step.
          C_INT Task = mTask;

          if ((Task == 4 || Task == 5) &&
              mLsodaStatus == 2)
            {
              const C_FLOAT64 tcur = mDWork[12]; // RWORK(13), TCUR
              const C_FLOAT64 h = mDWork[11];    // RWORK(12), H
              const C_FLOAT64 hu = mDWork[10];   // RWORK(11), HU

              if ((tcur - EndTime) * h > 0.0)
                {
                  const C_FLOAT64 tBound =
                    tcur - hu * (1.0 + 100.0 * std::numeric_limits< C_FLOAT64 >::epsilon());

                  if ((tBound - EndTime) * h > 0.0)
                    mLsodaStatus = 1;
                  else
                    Task = 1;
                }
            }

          mLSODAR(&EvalF, //  1. evaluate F
                  &mData.dim, //  2. number of variables
                  mpY, //  3. the array of current concentrations
                  &mTime, //  4. the current time
                  &EndTime, //  5. the final time
                  &ITOL, //  6. error control
                  mpRelativeTolerance, //  7. relative tolerance array
                  mpAtol, //  8. absolute tolerance array
                  &Task, //  9. output by overshoot & interpolation
                  &mLsodaStatus, // 10. the state control variable
                  &one, // 11. further options (one)
                  mDWork.array(), // 12. the double work array
                  &DSize, // 13. the double work array size
                  mIWork.array(), // 14. the int work array
                  &ISize, // 15. the int work array size
                  &EvalJ, // 16. evaluate J (not given)
                  &mJType, // 17. type of j evaluation 2 internal full matrix
                  &EvalR, // 18. evaluate constraint functions
                  &mNumRoots, // 19. number of constraint functions g(i)
                  mRootsFound.array()); // 20. integer array of length NG for output of root information

          // There exist situations where LSODAR reports status = 3, which are actually status = -33
          // Obviously the trivial case is where LSODAR did not advance at all, i.e, the start time
          // equals the current time. It may also happen that a very small steps has been taken.
          // We reset short before we reach the internal step limit.
#ifdef DEBUG_FLOW
          std::cout << "mTime = " << mTime << ", EndTime = " << EndTime << ", mTask = " << mTask << ", mLsodaStatus = " << mLsodaStatus << ", mRootCounter = " << mRootCounter << std::endl;
          std::cout << "mRootsFound = " << mRootsFound << std::endl;
          std::cout << "Roots = " << mpContainer->getRoots() << std::endl;
          // std::cout << "mDWork = " << mDWork << std::endl;
          // std::cout << "mIWork = " << mIWork << std::endl;
#endif // DEBUG_FLOW

          if (mLsodaStatus == 3
              && mLastRootState.Status == ROOT)
            {
#ifdef DEBUG_FLOW
              std::cout << "LastRootsFound = " << mLastRootState.RootsFound << std::endl;
              std::cout << fabs(mTime - StartTime) << ", " << 100.0 * (fabs(mTime) + fabs(StartTime)) * std::numeric_limits< C_FLOAT64 >::epsilon() << std::endl;
              std::cout << fabs(mTime - mLastRootState.ContainerState[mpContainer->getCountFixedEventTargets()]) << ", " << 100.0 * (fabs(mTime) + fabs(mLastRootState.ContainerState[mpContainer->getCountFixedEventTargets()])) * std::numeric_limits< C_FLOAT64 >::epsilon() << std::endl;
#endif // DEBUG_FLOW

              if (fabs(mTime - StartTime) < 100.0 * (fabs(mTime) + fabs(StartTime)) * std::numeric_limits< C_FLOAT64 >::epsilon()
                  && (fabs(mTime - mLastRootState.ContainerState[mpContainer->getCountFixedEventTargets()]) < 100.0 * (fabs(mTime) + fabs(mLastRootState.ContainerState[mpContainer->getCountFixedEventTargets()])) * std::numeric_limits< C_FLOAT64 >::epsilon()
                  && !hasStateChanged(mLastRootState)
                  && !haveRootsChanged(mLastRootState)))
                {
                  mLsodaStatus = -33;
                  mRootCounter = 0;
                }

#ifdef XXXX
              else if (mRootCounter == 0 &&
                       fabs(mTime - StartTime) < 50.0 * (fabs(mTime) + fabs(StartTime)) * std::numeric_limits< C_FLOAT64 >::epsilon())
                {
                  if (!std::isnan(mLastRootState.ContainerState[0]))
                    {
                      std::cout << "Attempt to fix edge case:" << std::endl;
                      resetState(mLastRootState);

                      mLastRootState.Status = ROOT;
                      mLsodaStatus = 1;

                      return step(EndTime - mTime);
                    }
                }

#endif // XXXX
            }

          // Try without over shooting.
          if ((mLsodaStatus <= 0 && mLsodaStatus != -33) ||
              !mpContainer->isStateValid())
            {
              if (!final || mTask == 4 || mTask == 5)
                {
#ifdef DEBUG_FLOW
                  std::cout << "FAILURE: Attempt to prevent over shooting failed." << std::endl;
#endif // DEBUG_FLOW

                  Status = FAILURE;
                  mPeekAheadMode = false;

                  if (mLsodaStatus <= 0)
                    {
                      CCopasiMessage(CCopasiMessage::EXCEPTION, MCTrajectoryMethod + 6, mErrorMsg.str().c_str());
                    }
                  else
                    {
                      CCopasiMessage(CCopasiMessage::EXCEPTION, MCTrajectoryMethod + 25, mTime);
                    }
                }

              // We try to recover by preventing overshooting.
#ifdef DEBUG_NUMERICS
              std::cout << "State: " << mpContainer->getState(*mpReducedModel) << std::endl;
#endif // DEBUG_NUMERICS

              mContainerState = mLastSuccessState;

#ifdef DEBUG_NUMERICS
              std::cout << "State: " << mpContainer->getState(*mpReducedModel) << std::endl;
#endif // DEBUG_NUMERICS

              mTime = *mpContainerStateTime;
              mTask += 3;
              mDWork[0] = EndTime;
              stateChange(CMath::eStateChange::State);

#ifdef DEBUG_FLOW
              std::cout << "Attempting to prevent over shooting." << std::endl;
#endif // DEBUG_FLOW

              Status = step(deltaT);

              mTask -= 3;

              return Status;
            }
        }

#ifdef DEBUG_FLOW
      else
        {
          std::cout << "Continuing with state found by peek ahead." << std::endl;
          std::cout << "mTime = " << mTime << ", EndTime = " << EndTime << ", mTask = " << mTask << ", mLsodaStatus = " << mLsodaStatus << ", mRootCounter = " << mRootCounter << std::endl;
          std::cout << "mRootsFound = " << mRootsFound << std::endl;
          std::cout << "Roots = " << mpContainer->getRoots() << std::endl;
        }

#endif // DEBUG_FLOW

      switch (mLsodaStatus)
        {
          case -33:

            // Reset the integrator to the state before the failed integration.

            mContainerState = mLastSuccessState;
            mTime = *mpContainerStateTime;
            mpContainer->updateSimulatedValues(*mpReducedModel);

            mLsodaStatus = 1;

            if (mLastRootState.ContainerState[mpContainer->getCountFixedEventTargets()] == mTime)
              {
                mRootsFound = mLastRootState.RootsFound;
              }

            // Create a mask which hides all roots being constant and zero.
#ifdef DEBUG_FLOW
            std::cout << "Creating Root Mask." << std::endl;
#endif // DEBUG_FLOW

            {
              CRootMask CurrentMask = mRootMask;
              mRootMasking = RootMask::ALL;
              mRootMask.create(mRootMasking, mRootsFound);

              if (CurrentMask == mRootMask)
                Status = FAILURE;
              else
                return step(deltaT);
            }

            break;

          case 3:

            // If mLsodaStatus == 3 we have found a root. This needs to be indicated to
            // the caller as it is not sufficient to rely on the fact that T < TOUT
            if (!mPeekAheadMode)
              {
                saveState(mLastRootState, ROOT);
              }

            if (mRootMasking != RootMask::DISCRETE)
              {
                mRootMasking = RootMask::DISCRETE;
                mRootMask.setType(mRootMasking);
              }

            // To detect simultaneous roots we have to peek ahead, i.e., continue
            // integration until the state changes are larger than the relative tolerances
            if (!mPeekAheadMode)
              {
#ifdef DEBUG_FLOW
                std::cout << "Starting peek ahead." << std::endl;
#endif // DEBUG_FLOW

                Status = peekAhead();

#ifdef DEBUG_FLOW
                std::cout << "Finishing peek ahead." << std::endl;
#endif // DEBUG_FLOW
              }

            // It is sufficient to switch to 2. Eventual state changes due to events
            // are indicated via the method stateChanged()
            if (mLsodaStatus == 3)
              {
                mLsodaStatus = 2;
              }

            mLastRootState.Status = ROOT;
            Status = ROOT;
            break;

          default:
            // We made a successful step and therefore invalidate the last root state
            // Not so fast we may have continuous roots which remain 0
            if (mLastRootState.Status == ROOT
                && mRootMasking == RootMask::ALL)
              {
                mRootMasking = RootMask::DISCRETE;

                if (mRootMask.adjust(mRootMasking, mLastRootState.RootsFound))
                  {
                    mLastRootState.Status = FAILURE;

                    if (!mUseExternalRootFinder)
                      {
                        // removing the masking may result in a change of sign for the roots leading to LSODAR finding a root a the start
                        // we must update LSODA's internal root values.
                        CVector< C_FLOAT64 > Roots = mpContainer->getRoots();
                        mRootMask.apply(Roots);
                        mLSODAR.updateMaskedRootValues(Roots, mDWork.array());
                      }
                  }
              }
            break;
        }
    }
  else
    {
      mLSODA(&EvalF, //  1. evaluate F
             &mData.dim, //  2. number of variables
             mpY, //  3. the array of current concentrations
             &mTime, //  4. the current time
             &EndTime, //  5. the final time
             &ITOL, //  6. error control
             mpRelativeTolerance, //  7. relative tolerance array
             mpAtol, //  8. absolute tolerance array
             &mTask, //  9. output by overshoot & interpolation
             &mLsodaStatus, // 10. the state control variable
             &one, // 11. further options (one)
             mDWork.array(), // 12. the double work array
             &DSize, // 13. the double work array size
             mIWork.array(), // 14. the int work array
             &ISize, // 15. the int work array size
             EvalJ, // 16. evaluate J (not given)
             &mJType);        // 17. the type of jacobian calculate (2)

      if (mLsodaStatus <= 0 ||
          !mpContainer->isStateValid())
        {
          if (!final || mTask == 4 || mTask == 5)
            {
              Status = FAILURE;
              mPeekAheadMode = false;

              if (mLsodaStatus <= 0)
                {
                  CCopasiMessage(CCopasiMessage::EXCEPTION, MCTrajectoryMethod + 6, mErrorMsg.str().c_str());
                }
              else
                {
                  CCopasiMessage(CCopasiMessage::EXCEPTION, MCTrajectoryMethod + 25, mTime);
                }
            }

          // We try to recover by preventing overshooting.
#ifdef DEBUG_NUMERICS
          std::cout << "State: " << mpContainer->getState(*mpReducedModel) << std::endl;
#endif // DEBUG_NUMERICS

          mContainerState = mLastSuccessState;
#ifdef DEBUG_NUMERICS
          std::cout << "State: " << mpContainer->getState(*mpReducedModel) << std::endl;
#endif // DEBUG_NUMERICS

          mTime = *mpContainerStateTime;
          mTask += 3;
          mDWork[0] = EndTime;
          stateChange(CMath::eStateChange::State);

          Status = step(deltaT);
          mTask -= 3;

          return Status;
        }
    }

  *mpContainerStateTime = mTime;

  return Status;
}

void CLsodaMethod::start()
{
  CTrajectoryMethod::start();

  /* Reset lsoda */
  mLsodaStatus = 1;

  mTask = mpProblem == NULL ? 1 : mpProblem->getAutomaticStepSize() ? 5 : 1;
  mJType = 2;
  mErrorMsg.str("");

  mTime = *mpContainerStateTime;

  mTargetTime = mTime;
  mIntegrationScale = fabs(mTime);
  mRootCounter = 0;
  mPeekAheadMode = false;

  mNumRoots = (C_INT) mpContainer->getRoots().size();

  mRootsFoundInternal.resize(mNumRoots);
  mRootsFound.initialize(mRootsFoundInternal);
  mRootsFound = 0;

  mAtol = mpContainer->initializeAtolVector(*mpAbsoluteTolerance, *mpReducedModel);

  // We ignore fixed event targets and start with the time
  mData.dim = (C_INT)(mContainerState.size() - mpContainer->getCountFixedEventTargets());
  mpY = mpContainerStateTime;
  mpYdot = mpContainer->getRate(*mpReducedModel).array() + mpContainer->getCountFixedEventTargets();
  mpAtol = mAtol.array() + mpContainer->getCountFixedEventTargets();

  /* Configure lsoda(r) */
  mDWork.resize(22 + mData.dim * std::max<C_INT>(16, mData.dim + 9) + 3 * mNumRoots);
  mDWork[4] = mDWork[6] = mDWork[7] = mDWork[8] = mDWork[9] = 0.0;

  mDWork[5] = *mpMaxInternalStepSize;

  mIWork.resize(20 + mData.dim);
  mIWork[4] = mIWork[6] = mIWork[9] = 0;

  mIWork[5] = *mpMaxInternalSteps;
  mIWork[7] = 12;
  mIWork[8] = 5;

  if (mNumRoots > 0)
    {
      mRootMask.setMathContainer(mpContainer);
      mRootMask.setTolerance(*mpRelativeTolerance);
      mRootMasking = RootMask::DISCRETE;
      mRootMask.create(mRootMasking);

      mLSODAR.setOstream(mErrorMsg);

      if (mUseExternalRootFinder)
        mLSODAR.initializeExternalRootFinder(*mpRelativeTolerance, mRootMask);

      mLastRootState.ContainerState.resize(mContainerState.size());
      mLastRootState.ContainerState = std::numeric_limits< C_FLOAT64 >::quiet_NaN();
      mLastRootState.Status = FAILURE;
      mLastRootState.RootsFound.resize(mNumRoots);
      mLastRootState.RootsFound = 0;

      saveState(mSavedState, FAILURE);
    }
  else
    {
      mLSODA.setOstream(mErrorMsg);
    }

  return;
}

void CLsodaMethod::EvalF(const C_INT * n, const C_FLOAT64 * t, const C_FLOAT64 * y, C_FLOAT64 * ydot)
{static_cast<Data *>((void *) n)->pMethod->evalF(t, y, ydot);}

void CLsodaMethod::evalF(const C_FLOAT64 * t, const C_FLOAT64 * /* y */, C_FLOAT64 * ydot)
{
  *mpContainerStateTime = *t;

  mpContainer->updateSimulatedValues(*mpReducedModel);
  memcpy(ydot, mpYdot, mData.dim * sizeof(C_FLOAT64));

#ifdef DEBUG_NUMERICS
  std::cout << "State:     " << mpContainer->getState(false) << std::endl;
  std::cout << "Rate:      " << mpContainer->getRate(false) << std::endl;
#endif // DEBUG_NUMERICS

  return;
}

void CLsodaMethod::EvalR(const C_INT * n, const C_FLOAT64 * t, const C_FLOAT64 * y,
                         const C_INT * nr, C_FLOAT64 * r)
{static_cast<Data *>((void *) n)->pMethod->evalR(t, y, nr, r);}

void CLsodaMethod::evalR(const C_FLOAT64 * t, const C_FLOAT64 *  /* y */,
                         const C_INT *  nr, C_FLOAT64 * r)
{
  *mpContainerStateTime = *t;
  mpContainer->updateRootValues(*mpReducedModel);

  CVectorCore< C_FLOAT64 > RootValues(*nr, r);
  RootValues = mpContainer->getRoots();

#ifdef DEBUG_NUMERICS
  std::cout << "State: " << mpContainer->getState(*mpReducedModel) << std::endl;
  std::cout << "Roots: " << RootValues << std::endl;
#endif // DEBUG_OUTPUT

  if (!mUseExternalRootFinder)
    {
      mRootMask.apply(RootValues);

      // While a continuous mask is active, a root of exactly zero has been
      // replaced with +/-1 and a later departure is no longer a sign change.
      // Hold the current trigger side for that masked zero. A residual of a
      // few epsilons has to keep the mask, or the same root is reported again.
      // Hand the true value back only after it leaves the neighborhood the
      // mask was built for. An unmasked zero stays zero so a step that lands
      // on the root is still found.
      const C_FLOAT64 * pTrue = mpContainer->getRoots().array();
      CMathEvent::CTrigger::CRootProcessor ** ppRoot = mpContainer->getRootProcessors().array();
      const RootMask * pMask = mRootMask.begin();
      C_FLOAT64 * pOut = RootValues.array();

      for (C_INT i = 0; i < *nr; ++i, ++pTrue, ++ppRoot, ++pOut, ++pMask)
        {
          if ((*ppRoot)->mDiscrete)
            continue;

          // An unmasked zero has to stay zero. The root finder recognizes a
          // step that lands on the root only while the right value is exactly
          // zero; the stored trigger side is still the side from before the
          // crossing, so replacing that zero hides the root until the next step.
          if (*pTrue == 0.0)
            {
              if ((*pMask & RootMask::CONTINUOUS) != RootMask::NONE)
                *pOut = (*ppRoot)->isTrue() ? 1.0 : -1.0;
            }
          else if ((*pMask & RootMask::CONTINUOUS) != RootMask::NONE
                   && fabs(*pTrue) > mRootMask.continuousLimit(static_cast< size_t >(i)))
            *pOut = *pTrue;
        }
    }

#ifdef DEBUG_NUMERICS
  std::cout << "Roots: " << RootValues << std::endl;
#endif // DEBUG_NUMERICS
};

// static
void CLsodaMethod::EvalJ(const C_INT * n, const C_FLOAT64 * t, const C_FLOAT64 * y,
                         const C_INT * ml, const C_INT * mu, C_FLOAT64 * pd, const C_INT * nRowPD)
{static_cast<Data *>((void *) n)->pMethod->evalJ(t, y, ml, mu, pd, nRowPD);}

// virtual
void CLsodaMethod::evalJ(const C_FLOAT64 * /* t */ , const C_FLOAT64 * /* y */,
                         const C_INT * /* ml */, const C_INT * /* mu */, C_FLOAT64 * /* pd */, const C_INT * /* nRowPD */)
{
  // TODO Implement me.
}

bool CLsodaMethod::rootsLeavingThreshold()
{
  if (mNumRoots <= 0)
    return false;

  *mpContainerStateTime = mTime;
  mpContainer->updateRootValues(*mpReducedModel);

  const CVectorCore< C_FLOAT64 > & Roots = mpContainer->getRoots();
  CMathEvent::CTrigger::CRootProcessor ** ppRoot = mpContainer->getRootProcessors().array();
  const size_t n = std::min(Roots.size(), mpContainer->getRootProcessors().size());

  bool NeedDerivative = false;

  for (size_t i = 0; i < n; ++i)
    if (Roots[i] == 0.0)
      NeedDerivative = true;

  if (!NeedDerivative)
    return false;

  // The derivative perturbs the state. Restore it before integrating or
  // reporting the root.
  CVector< C_FLOAT64 > SavedState(mpContainer->getState(false));
  CVector< C_FLOAT64 > Derivatives(n);
  mpContainer->calculateRootDerivatives(Derivatives);
  mpContainer->setState(SavedState);
  mpContainer->updateSimulatedValues(*mpReducedModel);
  mpContainer->updateRootValues(*mpReducedModel);

  const size_t TimeIndex = mpContainer->getCountFixedEventTargets();
  const bool SameTime = mLastRootState.Status == ROOT
                        && mLastRootState.ContainerState.size() > TimeIndex
                        && mLastRootState.ContainerState[TimeIndex] == mTime
                        && mLastRootState.RootsFound.size() == n;

  CVector< C_INT > Found(static_cast< size_t >(mNumRoots));
  Found = 0;
  bool Any = false;

  for (size_t i = 0; i < n; ++i)
    {
      if (Roots[i] != 0.0)
        continue;

      CMathEvent::CTrigger::CRootProcessor * pRoot = ppRoot[i];
      const bool Equality = pRoot->isEquality();

      if (Equality)
        {
          if (!(Derivatives[i] < 0.0) || !pRoot->isTrue())
            continue;
        }
      else if (!(Derivatives[i] > 0.0) || pRoot->isTrue())
        continue;

      // Already reported at this time: toggling again would not change the
      // trigger, and returning ROOT again would not advance the integration.
      if (SameTime && mLastRootState.RootsFound[i] != 0)
        continue;

      // An assignment can land exactly on this threshold and toggle the
      // opposite direction at this instant. Drop that stamp so toggle()
      // records the leaving instead of keeping the old direction.
      pRoot->mLastToggleTime = std::numeric_limits< C_FLOAT64 >::quiet_NaN();

      Found[i] = static_cast< C_INT >(CMath::RootToggleType::ToggleBoth);
      Any = true;
    }

  if (Any)
    mRootsFound = Found;

  return Any;
}

CTrajectoryMethod::Status CLsodaMethod::peekAhead()
{
  // Save the current state
  State StartState;
  saveState(StartState, ROOT);

  mPeekAheadMode = true;
  Status PeekAheadStatus = ROOT;

  CVector< C_FLOAT64 > CurrentRoots = mpContainer->getRoots();
#ifdef DEBUG_NUMERICS
  std::cout << "Current Roots:        " << CurrentRoots << std::endl;
#endif // DEBUG_NUMERICS

  CVector< C_INT > CombinedRootsFound = mRootsFound;
#ifdef DEBUG_OUTPUT
  std::cout << "Combined Roots found: " << CombinedRootsFound << std::endl;
#endif // DEBUG_NUMERICS

  C_FLOAT64 MaxPeekAheadTime = std::max(mTargetTime, mTime * (1.0 + 2.0 * *mpRelativeTolerance));
  mLsodaStatus = 2;

  while (mPeekAheadMode)
    {
      switch (step(MaxPeekAheadTime - mTime))
        {
          case NORMAL:

            if (hasStateChanged(StartState))
              {
                // If we are here we are certain that the state has sufficiently changed.
                mPeekAheadMode = false;

                // It is possible that LSODA does not detect a root if the original root
                // value was very close to 0.0. We have a new root if we have a sign change.
                // This must have been at the start of the integration.
                C_INT * pCombinedRoot = CombinedRootsFound.array();
                C_INT * pCombinedRootEnd = pCombinedRoot + CombinedRootsFound.size();
                const C_FLOAT64 * pOldRoot = CurrentRoots.array();
                const C_FLOAT64 * pNewRoot = mpContainer->getRoots().array();

                for (; pCombinedRoot != pCombinedRootEnd; ++pCombinedRoot, ++pOldRoot, ++pNewRoot)
                  {
                    *pCombinedRoot |= (*pOldRoot **pNewRoot < 0.0);
                  }

                // Save the state for future use.
                saveState(mSavedState, NORMAL);

                // Set the result to the state when peakAhead was entered.
                resetState(StartState);
                mRootsFound = CombinedRootsFound;

#ifdef DEBUG_NUMERICS
                std::cout << "Current Roots:        " << mpContainer->getRoots() << std::endl;
                std::cout << "Combined Roots found: " << CombinedRootsFound << std::endl;
#endif // DEBUG_OUTPUT
              }
            else
              {
                // If we are here LSODA returned with status -33, i.e.
                // time did not advanced due to to indistinguishable roots

                // Root masking has been enabled in step and the integrator is ready
                // to continue with the previous state.

                // Remove masked roots from the result set
                const RootMask * pMask = mRootMask.begin();
                const RootMask * pMaskEnd = mRootMask.end();
                C_INT * pCombinedRoot = CombinedRootsFound.array();

                PeekAheadStatus = NORMAL;

                for (; pMask != pMaskEnd; ++pMask, ++pCombinedRoot)
                  {
                    if (*pMask != RootMask::NONE)
                      {
                        *pCombinedRoot = 0;
                      }

                    if (*pCombinedRoot)
                      {
                        PeekAheadStatus = ROOT;
                      }
                  }

                saveState(mLastRootState, ROOT);
              }

            break;

          case ROOT:
          {
            // Check whether the new state is within the tolerances
            if (hasStateChanged(StartState))
              {
                // If we are here we are certain that the state has sufficiently changed.
                mPeekAheadMode = false;

                // Save the state for future use.
                saveState(mSavedState, ROOT);

                // Set the result to the state when peakAhead was entered.
                resetState(StartState);
              }
            else
              {
                // We found more roots within the desired tolerance
                // Combine all the roots
                C_INT * pRoot = mRootsFound.array();
                C_INT * pRootEnd = pRoot + mRootsFound.size();
                C_INT * pCombinedRoot = CombinedRootsFound.array();
                bool FoundNewRoot = false;

                for (; pRoot != pRootEnd; ++pRoot, ++pCombinedRoot)
                  {
                    if (*pCombinedRoot > 0) continue;

                    if (*pRoot > 0)
                      {
                        *pCombinedRoot = 1;
                        FoundNewRoot = true;
                      }
                  }

                if (!FoundNewRoot)
                  {
                    mRootMasking = RootMask::DISCRETE;
                    mRootMask.setType(mRootMasking);
                  }

                mRootsFound = CombinedRootsFound;
                saveState(mLastRootState, ROOT);

                // We can safely advance the start state to include the new roots.
                saveState(StartState, ROOT);
#ifdef DEBUG_NUMERICS
                std::cout << "Combined Roots found: " << CombinedRootsFound << std::endl;
#endif // DEBUG_NUMERICS
              }
          }
          break;

          case FAILURE:
            // We pretend that we we did not fail
            // Since continuation fails we attempt restart
            resetState(StartState);
            mLsodaStatus = 1;
            mRootCounter = 0;

            // Invalidate the saved state
            mSavedState.Status = FAILURE;
            mPeekAheadMode = false;
            break;
        }
    }

  mRootsFound = CombinedRootsFound;

  return PeekAheadStatus;
}

bool CLsodaMethod::hasStateChanged(const CLsodaMethod::State & startState) const
{
  // Check whether we are at the start of the integrations, i.e., the start state time is NaN.
  if (std::isnan(startState.ContainerState[mpContainer->getCountFixedEventTargets()]))
    {
      return true;
    }

  // Check whether the new state is within the tolerances
  const C_FLOAT64 * pOld = startState.ContainerState.begin();
  const C_FLOAT64 * pOldEnd = startState.ContainerState.end();
  const C_FLOAT64 * pNew = mContainerState.array();
  const C_FLOAT64 * pAtol = mAtol.array();

  for (; pOld != pOldEnd; ++pOld, ++pNew, ++pAtol)
    {
      if ((2.0 * fabs(*pNew - *pOld) > fabs(*pNew + *pOld) **mpRelativeTolerance) &&
          fabs(*pNew) > *pAtol &&
          fabs(*pOld) > *pAtol)
        {
          return true;
        }
    }

  return false;
}

bool CLsodaMethod::haveRootsChanged(const CLsodaMethod::State & startState) const
{
  // Check whether new roots where found
  const C_INT * pOldRoot = startState.RootsFound.begin();
  const C_INT * pOldRootEnd = startState.RootsFound.end();
  const C_INT * pFound = mRootsFound.begin();

  for (; pOldRoot != pOldRootEnd; ++pOldRoot, ++pFound)
    if (*pFound > *pOldRoot)
      return true;

  return false;
}

void CLsodaMethod::saveState(CLsodaMethod::State & state, const CTrajectoryMethod::Status & status) const
{
  *mpContainerStateTime = mTime;

  state.ContainerState = mContainerState;
  state.DWork = mDWork;
  state.IWork = mIWork;
  state.RootsFound = mRootsFound;
  state.RootMask_ = mRootMask;
  state.RootMasking = mRootMasking;
  state.Status = status;

  mLSODAR.saveState(state.LsodaState);
}

void CLsodaMethod::resetState(CLsodaMethod::State & state)
{
  mLsodaStatus = (state.Status == ROOT) ? 3 : 2;

  mContainerState = state.ContainerState;
  mTime = *mpContainerStateTime;
  mDWork = state.DWork;
  mIWork = state.IWork;
  mRootsFound = state.RootsFound;
  mRootMask = state.RootMask_;
  mRootMasking = state.RootMasking;

  mLSODAR.resetState(state.LsodaState);
}

//virtual
C_FLOAT64 CLsodaMethod::getEstimatedError() const
{
  if(mpRelativeTolerance)
    return *mpRelativeTolerance;

  return std::numeric_limits< C_FLOAT64 >::quiet_NaN();
}
