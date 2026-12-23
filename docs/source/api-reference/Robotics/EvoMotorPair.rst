``EvoMotorPair``
================

.. doxygenclass:: EvoMotorPair
   :project: API

.. rubric:: Initialisation & Setup

.. doxygenfunction:: EvoMotorPair::EvoMotorPair(EvoMotor *m1, EvoMotor *m2, EvoIMU *imu)
   :project: API

.. doxygenfunction:: EvoMotorPair::EvoMotorPair(EvoMotor &left, EvoMotor &right, float wheel_diameter, float axle_track, float trim)
   :project: API

.. doxygenfunction:: EvoMotorPair::setStartSpeed
   :project: API  

.. doxygenfunction:: EvoMotorPair::setEndSpeed
   :project: API

.. doxygenfunction:: EvoMotorPair::setAcceleration
   :project: API  

.. doxygenfunction:: EvoMotorPair::getAcceleration
   :project: API  

.. doxygenfunction:: EvoMotorPair::setDeceleration
   :project: API  

.. doxygenfunction:: EvoMotorPair::getDeceleration
   :project: API  
   
.. doxygenfunction:: EvoMotorPair::setSyncPID
   :project: API  

.. doxygenfunction:: EvoMotorPair::setGyroPID
   :project: API  

.. doxygenfunction:: EvoMotorPair::setStopBehavior
   :project: API

.. rubric:: Control Functions

.. doxygenfunction:: EvoMotorPair::move
   :project: API  

.. doxygenfunction:: EvoMotorPair::moveDegrees
   :project: API  
   
.. doxygenfunction:: EvoMotorPair::moveTime
   :project: API  

.. doxygenfunction:: EvoMotorPair::StraightDegreesIMU
   :project: API  

.. doxygenfunction:: EvoMotorPair::spotTurnGyro
   :project: API 

.. doxygenfunction:: EvoMotorPair::stop
   :project: API  

.. doxygenfunction:: EvoMotorPair::brake
   :project: API  

.. doxygenfunction:: EvoMotorPair::coast
   :project: API  

.. doxygenfunction:: EvoMotorPair::hold
   :project: API 
   
.. doxygenfunction:: EvoMotorPair::resetAngle
   :project: API

.. rubric:: mm and degrees (EvoX1EV2)

.. doxygenfunction:: EvoMotorPair::set_robot
   :project: API

.. doxygenfunction:: EvoMotorPair::straight
   :project: API

.. doxygenfunction:: EvoMotorPair::turn
   :project: API

.. doxygenfunction:: EvoMotorPair::arc
   :project: API

.. doxygenfunction:: EvoMotorPair::arc_distance
   :project: API

.. doxygenfunction:: EvoMotorPair::drive
   :project: API

.. doxygenfunction:: EvoMotorPair::settings(float straight_speed, evolib::Acceleration straight_acceleration, float turn_rate, evolib::Acceleration turn_acceleration)
   :project: API

.. doxygenfunction:: EvoMotorPair::settings(float straight_speed, evolib::Acceleration straight_acceleration)
   :project: API

.. doxygenfunction:: EvoMotorPair::use_gyro(EvoHeading &gyro)
   :project: API

.. doxygenfunction:: EvoMotorPair::use_gyro(bool on)
   :project: API

.. doxygenfunction:: EvoMotorPair::distance
   :project: API

.. doxygenfunction:: EvoMotorPair::angle
   :project: API

.. doxygenfunction:: EvoMotorPair::state
   :project: API

.. doxygenfunction:: EvoMotorPair::reset
   :project: API

.. doxygenfunction:: EvoMotorPair::done
   :project: API

.. doxygenfunction:: EvoMotorPair::stalled
   :project: API

.. doxygenfunction:: EvoMotorPair::last_error
   :project: API
