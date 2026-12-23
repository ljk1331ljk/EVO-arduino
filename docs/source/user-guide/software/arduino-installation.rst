Arduino IDE
=========================

The Arduino IDE 2 is an improvement of the classic IDE, with increased performance, improved user interface and many new features, such as autocompletion, a built-in debugger and syncing sketches with Arduino Cloud.

.. note:: 

   You will need to use Arduino IDE 2.X to program the EVOX1. If you are using Arduino IDE 1.X, you will not be able to program the EVOX1.

IDE Installation
----------------

.. card:: Steps to Download Arduino IDE

   1. Go to the official Arduino IDE `download page <https://www.arduino.cc/en/software>`_

   2. Download the version for your operating system:

      * Windows: ``.exe`` installer or ``.zip`` (portable version)
      * Mac: ``.dmg`` installer
      * Linux: ``.AppImage`` or ``package`` for your distribution

   3. Install Arduino IDE by following the on-screen instructions

   4. If you do not have git installed or see the following error when trying to install the library:

      .. code-block:: text

         UserSideException: Please install Git client from https://git-scm.com/downloads_ and make sure to add it to your system PATH during installation.

      Look for the Github Actions extension in VSCode to install git on your system.

      .. figure:: /_static/images/github-actions-extension.png
         :alt: ESP32 Board
         :width: 80%
         :align: center



Board Installation
------------------

.. grid:: 1 2 2 2
   :gutter: 2

   .. grid-item::

      1. Open the Boards Manager from the left panel
      2. Search for "esp32"
      3. Install **esp32 by Espressif Systems** board

   .. grid-item::

      .. figure:: /_static/images/library-board-install-ino.png
         :alt: ESP32 Board
         :width: 100%
         :align: center

Evo Boards
^^^^^^^^^^

The Evo board package adds the Evo boards to the Tools menu. You need it for the EvoX1P and the EvoX1EV2. For the EvoX1E it is optional.

1. Go to File :octicon:`arrow-right` Preferences and add this line to **Additional boards manager URLs**:

   .. code-block:: text

      https://raw.githubusercontent.com/ljk1331ljk/EVO-arduino/main/boards/package_evo_index.json

2. Search for "evo" in the Boards Manager and install **Evo Boards**. Keep **esp32 by Espressif Systems** installed, version 3 or newer: the Evo boards use it.

The Boards Manager shows when there is an update.

Library Installation
--------------------

1. Go to to the `Evo Github Releases Page <https://github.com/ljk1331ljk/EVO-arduino/releases>`_

2. Download the Source code ``.zip`` under Assets from the latest release.

3. In ArduinoIDE:

   - Click on Sketch on the top left bar
   - Include Library 
   - Add ``.zip`` Library and    
   - Select the file just downloaded.

   .. figure:: /_static/gifs/install-library-ino.gif
      :alt: Revealing Library Folder in Explorer
      :width: 100%
      :align: center

Updating EVO Library
--------------------

To update the EVO library when there is a new relsease available repeat the steps in :ref:`Library Installation` and the library will be overwritten.