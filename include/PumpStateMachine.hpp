    #pragma once

    #include "CommandParser.hpp"
    #include "VolumeTracker.hpp"
    #include "AlarmManager.hpp"
    #include <cstdint>

    enum class PumpState : uint8_t
    {
        IDLE,
        PRIMING,
        INFUSING,
        PAUSED,
        OCCLUSION_ALARM,
        COMPLETE
    };

    class PumpStateMachine
    {
    public:
        static constexpr int32_t PRIMING_VOLUME_UL = 1000;

        PumpStateMachine(VolumeTracker& tracker,
                        AlarmManager&  alarmManager);

        void        handleCommand(ParsedCommand cmd);
        void        stepperTick();
         void        updateCurrentPressure(int32_t pressure);

        PumpState   getCurrentState() const;
        int32_t     getTargetVolume() const;
        int32_t     getTargetSpeed()  const;
        bool        isRateSet()       const;
        bool        isPrimingDone()   const;
        void        clearPrimingDone();
        const char* getStateName()    const;
        #ifdef UNIT_TEST
            // Test-only helpers
            void setStateForTest(PumpState state)
            {
                m_state = state;
            }

            void transitionToForTest(PumpState state)
            {
                transitionTo(state);
            }
        #endif


    private:
        VolumeTracker& m_tracker;
        AlarmManager&  m_alarmMgr;

        PumpState m_state;
        int32_t   m_targetVolume;
        int32_t   m_targetSpeed;
        bool      m_rateSet;
        bool      m_primingDone;
        bool      m_primingStarted;
        int32_t   m_primingSteps;
        int32_t   m_primingTargetSteps;
        int32_t   m_currentPressure; 
        void transitionTo(PumpState newState);

        void onEnterIdle();
        void onEnterPriming();
        void onEnterInfusing();
        void onEnterPaused();
        void onEnterOcclusionAlarm();
        void onEnterComplete();

        void doSetRate(int32_t volume, int32_t speed);
        void doPriming();
        void doStart();
        void doPause();
        void doStop();
        void doBlockage();
        void doResolved();
    };