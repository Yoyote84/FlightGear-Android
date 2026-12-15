# Native FlightGear Main source set for Android.
# Prefer the real upstream FlightGear/SimGear implementations. Android-specific
# compatibility belongs in the build configuration, not in replacement stubs.
set(FLIGHTGEAR_MAIN_SOURCES
    "${FLIGHTGEAR_ROOT}/src/Main/fg_commands.cxx"
    "${FLIGHTGEAR_ROOT}/src/Main/fg_init.cxx"
    "${FLIGHTGEAR_ROOT}/src/Main/fg_io.cxx"
    "${FLIGHTGEAR_ROOT}/src/Main/fg_os_common.cxx"
    "${FLIGHTGEAR_ROOT}/src/Main/fg_scene_commands.cxx"
    "${FLIGHTGEAR_ROOT}/src/Main/fg_props.cxx"
    "${FLIGHTGEAR_ROOT}/src/Main/FGInterpolator.cxx"
    "${FLIGHTGEAR_ROOT}/src/Main/globals.cxx"
    "${FLIGHTGEAR_ROOT}/src/Main/locale.cxx"
    "${FLIGHTGEAR_ROOT}/src/Main/logger.cxx"
    "${FLIGHTGEAR_ROOT}/src/Main/options.cxx"
    "${FLIGHTGEAR_ROOT}/src/Main/positioninit.cxx"
    "${FLIGHTGEAR_ROOT}/src/Main/subsystemFactory.cxx"
    "${FLIGHTGEAR_ROOT}/src/Main/util.cxx"
    "${FLIGHTGEAR_ROOT}/src/Main/XLIFFParser.cxx"
    "${FLIGHTGEAR_ROOT}/src/Main/ErrorReporter.cxx"
    "${FLIGHTGEAR_ROOT}/src/FDM/flightProperties.cxx"

    "${SIMGEAR_ROOT}/simgear/props/AtomicChangeListener.cxx"
    "${SIMGEAR_ROOT}/simgear/props/condition.cxx"
    "${SIMGEAR_ROOT}/simgear/props/easing_functions.cxx"
    "${SIMGEAR_ROOT}/simgear/props/PropertyBasedElement.cxx"
    "${SIMGEAR_ROOT}/simgear/props/PropertyBasedMgr.cxx"
    "${SIMGEAR_ROOT}/simgear/props/PropertyInterpolationMgr.cxx"
    "${SIMGEAR_ROOT}/simgear/props/PropertyInterpolator.cxx"
    "${SIMGEAR_ROOT}/simgear/props/propertyObject.cxx"
    "${SIMGEAR_ROOT}/simgear/props/props.cxx"
    "${SIMGEAR_ROOT}/simgear/props/props_io.cxx"
    "${SIMGEAR_ROOT}/simgear/math/interpolater.cxx"
    "${SIMGEAR_ROOT}/simgear/math/sg_random.cxx"
    "${SIMGEAR_ROOT}/simgear/threads/SGThread.cxx"

    # Real SimGear HTTP implementation.
    "${SIMGEAR_ROOT}/simgear/io/HTTPClient.cxx"
    "${SIMGEAR_ROOT}/simgear/io/HTTPFileRequest.cxx"
    "${SIMGEAR_ROOT}/simgear/io/HTTPMemoryRequest.cxx"
    "${SIMGEAR_ROOT}/simgear/io/HTTPRequest.cxx"
    "${SIMGEAR_ROOT}/simgear/io/HTTPRepository.cxx"
    "${SIMGEAR_ROOT}/simgear/io/iochannel.cxx"
    "${SIMGEAR_ROOT}/simgear/io/lowlevel.cxx"
    "${SIMGEAR_ROOT}/simgear/io/sg_file.cxx"
    "${SIMGEAR_ROOT}/simgear/io/sg_serial.cxx"
    "${SIMGEAR_ROOT}/simgear/io/sg_socket.cxx"
    "${SIMGEAR_ROOT}/simgear/io/sg_socket_udp.cxx"

    "${SIMGEAR_ROOT}/simgear/debug/logstream.cxx"
    "${SIMGEAR_ROOT}/simgear/debug/BufferedLogCallback.cxx"
    "${SIMGEAR_ROOT}/simgear/debug/LogCallback.cxx"
    "${SIMGEAR_ROOT}/simgear/debug/LogEntry.cxx"
    "${SIMGEAR_ROOT}/simgear/debug/logdelta.cxx"
    "${SIMGEAR_ROOT}/simgear/debug/ErrorReportingCallback.cxx"
    "${SIMGEAR_ROOT}/simgear/debug/Reporting.cxx"
    "${SIMGEAR_ROOT}/simgear/timing/lowleveltime.cxx"
    "${SIMGEAR_ROOT}/simgear/timing/sg_time.cxx"
    "${SIMGEAR_ROOT}/simgear/timing/timestamp.cxx"
    "${SIMGEAR_ROOT}/simgear/timing/timezone.cxx"
    "${SIMGEAR_ROOT}/simgear/timing/zonedetect.c"
    "${SIMGEAR_ROOT}/simgear/misc/sg_path.cxx"
    "${SIMGEAR_ROOT}/simgear/misc/sg_dir.cxx"
    "${SIMGEAR_ROOT}/simgear/misc/strutils.cxx"
    "${SIMGEAR_ROOT}/simgear/io/iostreams/sgstream.cxx"
    "${SIMGEAR_ROOT}/simgear/io/iostreams/gzfstream.cxx"
    "${SIMGEAR_ROOT}/simgear/io/iostreams/gzcontainerfile.cxx"
    "${SIMGEAR_ROOT}/simgear/io/iostreams/CharArrayStream.cxx"
    "${SIMGEAR_ROOT}/simgear/io/iostreams/zlibstream.cxx"
    "${SIMGEAR_ROOT}/simgear/embedded_resources/EmbeddedResource.cxx"
    "${SIMGEAR_ROOT}/simgear/embedded_resources/EmbeddedResourceManager.cxx"
    "${SIMGEAR_ROOT}/simgear/embedded_resources/EmbeddedResourceProxy.cxx"
    "${SIMGEAR_ROOT}/simgear/scene/sky/sky.cxx"

    # Real FlightGear implementations for the linker failures from the previous CI gate.
    "${FLIGHTGEAR_ROOT}/src/Aircraft/replay.cxx"
    "${FLIGHTGEAR_ROOT}/src/Aircraft/replay-internal.cxx"
    "${FLIGHTGEAR_ROOT}/src/Network/HTTPClient.cxx"
    "${FLIGHTGEAR_ROOT}/src/Airports/xmlloader.cxx"

    # Core sources from upstream FlightGear's Network component. fg_io.cxx
    # constructs these protocol classes directly in FGIO::parse_port_config().
    "${FLIGHTGEAR_ROOT}/src/Network/ATC-Inputs.cxx"
    "${FLIGHTGEAR_ROOT}/src/Network/ATC-Main.cxx"
    "${FLIGHTGEAR_ROOT}/src/Network/ATC-Outputs.cxx"
    "${FLIGHTGEAR_ROOT}/src/Network/AV400.cxx"
    "${FLIGHTGEAR_ROOT}/src/Network/AV400Sim.cxx"
    "${FLIGHTGEAR_ROOT}/src/Network/AV400WSim.cxx"
    "${FLIGHTGEAR_ROOT}/src/Network/atlas.cxx"
    "${FLIGHTGEAR_ROOT}/src/Network/DNSClient.cxx"
    "${FLIGHTGEAR_ROOT}/src/Network/flarm.cxx"
    "${FLIGHTGEAR_ROOT}/src/Network/garmin.cxx"
    "${FLIGHTGEAR_ROOT}/src/Network/generic.cxx"
    "${FLIGHTGEAR_ROOT}/src/Network/igc.cxx"
    "${FLIGHTGEAR_ROOT}/src/Network/joyclient.cxx"
    "${FLIGHTGEAR_ROOT}/src/Network/jsclient.cxx"
    "${FLIGHTGEAR_ROOT}/src/Network/lfsglass.cxx"
    "${FLIGHTGEAR_ROOT}/src/Network/native.cxx"
    "${FLIGHTGEAR_ROOT}/src/Network/native_structs.cxx"
    "${FLIGHTGEAR_ROOT}/src/Network/native_ctrls.cxx"
    "${FLIGHTGEAR_ROOT}/src/Network/native_fdm.cxx"
    "${FLIGHTGEAR_ROOT}/src/Network/native_gui.cxx"
    "${FLIGHTGEAR_ROOT}/src/Network/nmea.cxx"
    "${FLIGHTGEAR_ROOT}/src/Network/opengc.cxx"
    "${FLIGHTGEAR_ROOT}/src/Network/propsProtocol.cxx"
    "${FLIGHTGEAR_ROOT}/src/Network/protocol.cxx"
    "${FLIGHTGEAR_ROOT}/src/Network/pve.cxx"
    "${FLIGHTGEAR_ROOT}/src/Network/ray.cxx"
    "${FLIGHTGEAR_ROOT}/src/Network/rul.cxx"

    # FlightGear Viewer component implementations required by CameraGroup,
    # graphics-context operations and the Android-compatible OSG viewer loop.
    # NOTE: fg_os_osgviewer.cxx is included directly in flightgear_android_runtime.cpp
    # to avoid duplicate symbol linkage. Do not add it here.
    "${FLIGHTGEAR_ROOT}/src/Viewer/CameraGroup.cxx"
    "${FLIGHTGEAR_ROOT}/src/Viewer/FGEventHandler.cxx"
    "${FLIGHTGEAR_ROOT}/src/Viewer/WindowBuilder.cxx"
    "${FLIGHTGEAR_ROOT}/src/Viewer/WindowSystemAdapter.cxx"
    "${FLIGHTGEAR_ROOT}/src/Viewer/ViewPropertyEvaluator.cxx"
    "${FLIGHTGEAR_ROOT}/src/Viewer/renderer.cxx"
    "${FLIGHTGEAR_ROOT}/src/Viewer/splash.cxx"
    "${FLIGHTGEAR_ROOT}/src/Viewer/view.cxx"
    "${FLIGHTGEAR_ROOT}/src/Viewer/viewmgr.cxx"
    "${FLIGHTGEAR_ROOT}/src/Viewer/sview.cxx"
    "${FLIGHTGEAR_ROOT}/src/Viewer/GraphicsPresets.cxx"
    "${FLIGHTGEAR_ROOT}/src/Viewer/PluginLoader.cxx"
    "${FLIGHTGEAR_ROOT}/src/Scripting/NasalSys.cxx"
    "${FLIGHTGEAR_ROOT}/src/GUI/MouseCursor.cxx"
    "${FLIGHTGEAR_ROOT}/src/GUI/gui_funcs.cxx"
    "${FGOSG_ROOT}/src/osg/BufferObject.cpp"
    "${FGOSG_ROOT}/src/osg/ContextData.cpp"
    "${FGOSG_ROOT}/src/osg/DisplaySettings.cpp"
    "${FGOSG_ROOT}/src/osg/GLExtensions.cpp"
    "${FGOSG_ROOT}/src/osg/Matrixd.cpp"
    "${FGOSG_ROOT}/src/osg/Matrixf.cpp"
    "${FGOSG_ROOT}/src/osg/NodeVisitor.cpp"
    "${FGOSG_ROOT}/src/osg/Texture2D.cpp"
    "${FGOSG_ROOT}/src/osg/Transform.cpp"
    "${FGOSG_ROOT}/src/osg/ConvexPlanarOccluder.cpp"
    "${FGOSG_ROOT}/src/osg/ConvexPlanarPolygon.cpp"
    "${FGOSG_ROOT}/src/osg/Geode.cpp"
    "${FGOSG_ROOT}/src/osg/GraphicsContext.cpp"
    "${FGOSG_ROOT}/src/osg/OperationThread.cpp"
    "${FGOSG_ROOT}/src/osg/GraphicsThread.cpp"
    "${FGOSG_ROOT}/src/osg/View.cpp"
    "${FGOSG_ROOT}/src/osg/ArgumentParser.cpp"
    "${FGOSG_ROOT}/src/osg/Quat.cpp"
    "${FGOSG_ROOT}/src/osg/Math.cpp"
    "${FGOSG_ROOT}/src/osg/dxtctool.cpp"
    "${FGOSG_ROOT}/src/osg/AttributeDispatchers.cpp"
    "${FGOSG_ROOT}/src/osg/ShaderComposer.cpp"
    "${FGOSG_ROOT}/src/osg/GraphicsCostEstimator.cpp"
    "${FGOSG_ROOT}/src/osg/glu/libutil/mipmap.cpp"
    "${FGOSG_ROOT}/src/osg/glu/libutil/error.cpp"
    "${FGOSG_ROOT}/src/osg/Timer.cpp"
    "${FGOSG_ROOT}/src/OpenThreads/pthreads/PThread.cpp"
    "${FGOSG_ROOT}/src/OpenThreads/pthreads/PThreadBarrier.cpp"
    "${FGOSG_ROOT}/src/OpenThreads/pthreads/PThreadCondition.cpp"
    "${FGOSG_ROOT}/src/OpenThreads/pthreads/PThreadMutex.cpp"
    "${FGOSG_ROOT}/src/OpenThreads/common/Atomic.cpp"
    "${FGOSG_ROOT}/src/OpenThreads/common/Version.cpp"
    "${FGOSG_ROOT}/src/osg/GLObjects.cpp"
    "${FGOSG_ROOT}/src/osg/Image.cpp"
    "${FGOSG_ROOT}/src/osg/Group.cpp"
    "${FGOSG_ROOT}/src/osg/Node.cpp"
    "${FGOSG_ROOT}/src/osg/Geometry.cpp"
    "${FGOSG_ROOT}/src/osg/Notify.cpp"
    "${FGOSG_ROOT}/src/osg/OccluderNode.cpp"
    "${FGOSG_ROOT}/src/osg/Referenced.cpp"
    "${FGOSG_ROOT}/src/osg/Object.cpp"
    "${FGOSG_ROOT}/src/osg/Drawable.cpp"
    "${FGOSG_ROOT}/src/osg/ApplicationUsage.cpp"
    "${FGOSG_ROOT}/src/osg/CopyOp.cpp"
    "${FGOSG_ROOT}/src/osg/StateAttribute.cpp"
    "${FGOSG_ROOT}/src/osg/StateSet.cpp"
    "${FGOSG_ROOT}/src/osg/VertexArrayState.cpp"
    "${FGOSG_ROOT}/src/osg/Array.cpp"
    "${FGOSG_ROOT}/src/osg/BlendFunc.cpp"
    "${FGOSG_ROOT}/src/osg/Callback.cpp"
    "${FGOSG_ROOT}/src/osg/Observer.cpp"
    "${FGOSG_ROOT}/src/osg/PrimitiveSet.cpp"
    "${FGOSG_ROOT}/src/osg/Program.cpp"
    "${FGOSG_ROOT}/src/osg/Shader.cpp"
    "${FGOSG_ROOT}/src/osg/Shape.cpp"
    "${FGOSG_ROOT}/src/osg/State.cpp"
    "${FGOSG_ROOT}/src/osg/Texture.cpp"
    "${FGOSG_ROOT}/src/osg/UserDataContainer.cpp"
    "${FGOSG_ROOT}/src/osg/Uniform.cpp"

    # Sous-systemes FlightGears requis par fg_init.cxx et fgCreateSubsystems()
    # (initialisation, environnement, scenery, son, GUI, navaids, add-ons).
    "${FLIGHTGEAR_ROOT}/src/Aircraft/controls.cxx"
    "${FLIGHTGEAR_ROOT}/src/Aircraft/FlightHistory.cxx"
    "${FLIGHTGEAR_ROOT}/src/Aircraft/initialstate.cxx"
    "${FLIGHTGEAR_ROOT}/src/GUI/MessageBox.cxx"
    "${FLIGHTGEAR_ROOT}/src/GUI/new_gui.cxx"
    "${FLIGHTGEAR_ROOT}/src/GUI/Highlight.cxx"
    "${FLIGHTGEAR_ROOT}/src/Scenery/scenery.cxx"
    "${FLIGHTGEAR_ROOT}/src/Sound/soundmanager.cxx"
    "${FLIGHTGEAR_ROOT}/src/Navaids/NavDataCache.cxx"
    "${FLIGHTGEAR_ROOT}/src/Add-ons/AddonManager.cxx"
    "${FLIGHTGEAR_ROOT}/src/Time/TimeManager.cxx"

    # FDM (Flight Dynamics Model) - JSBSim pour C172P
    "${FLIGHTGEAR_ROOT}/src/FDM/fdm_shell.cxx"
    "${FLIGHTGEAR_ROOT}/src/FDM/groundreactions.cxx"
    "${FLIGHTGEAR_ROOT}/src/FDM/groundcache.cxx"
    "${FLIGHTGEAR_ROOT}/src/FDM/flight.cxx"
    "${FLIGHTGEAR_ROOT}/src/FDM/JSBSim/JSBSim.cxx"
    "${FLIGHTGEAR_ROOT}/src/FDM/YASim/YASim.cxx"
    "${FLIGHTGEAR_ROOT}/src/FDM/NullFDM.cxx"

    # Autopilot / Property Rules (requis par fgCreateSubsystems)
    "${FLIGHTGEAR_ROOT}/src/Autopilot/autopilotgroup.cxx"
    "${FLIGHTGEAR_ROOT}/src/Autopilot/autopilot.cxx"
    "${FLIGHTGEAR_ROOT}/src/Autopilot/route_mgr.cxx"

    # Systems (requis par fgCreateSubsystems - FGSystemMgr)
    "${FLIGHTGEAR_ROOT}/src/Systems/system_mgr.cxx"
    "${FLIGHTGEAR_ROOT}/src/Systems/vacuum.cxx"
    "${FLIGHTGEAR_ROOT}/src/Systems/static.cxx"
    "${FLIGHTGEAR_ROOT}/src/Systems/pitot.cxx"
    "${FLIGHTGEAR_ROOT}/src/Systems/electrical.cxx"

    # Environment (FGEnvironmentMgr)
    "${FLIGHTGEAR_ROOT}/src/Environment/environment_mgr.cxx"

    # Input (FGInput)
    "${FLIGHTGEAR_ROOT}/src/Input/input.cxx"

    # HTTP daemon (FGHttpd)
    "${FLIGHTGEAR_ROOT}/src/Network/http/httpd.cxx"

    # Tide (FGTide)
    "${FLIGHTGEAR_ROOT}/src/Time/tide.cxx"

    # Instrumentation Manager (FGInstrumentMgr)
    "${FLIGHTGEAR_ROOT}/src/Instrumentation/instrument_mgr.cxx"

    # Instruments de base (requis par FGInstrumentMgr)
    "${FLIGHTGEAR_ROOT}/src/Instrumentation/heading_indicator.cxx"
    "${FLIGHTGEAR_ROOT}/src/Instrumentation/heading_indicator_fg.cxx"
    "${FLIGHTGEAR_ROOT}/src/Instrumentation/heading_indicator_dg.cxx"
    "${FLIGHTGEAR_ROOT}/src/Instrumentation/vertical_speed_indicator.cxx"
    "${FLIGHTGEAR_ROOT}/src/Instrumentation/turn_indicator.cxx"
    "${FLIGHTGEAR_ROOT}/src/Instrumentation/slip_skid_ball.cxx"
    "${FLIGHTGEAR_ROOT}/src/Instrumentation/altimeter.cxx"
    "${FLIGHTGEAR_ROOT}/src/Instrumentation/airspeed_indicator.cxx"
    "${FLIGHTGEAR_ROOT}/src/Instrumentation/attitude_indicator.cxx"
    "${FLIGHTGEAR_ROOT}/src/Instrumentation/mag_compass.cxx"
    "${FLIGHTGEAR_ROOT}/src/Instrumentation/gps.cxx"
    "${FLIGHTGEAR_ROOT}/src/Instrumentation/navradio.cxx"
    "${FLIGHTGEAR_ROOT}/src/Instrumentation/commradio.cxx"
    "${FLIGHTGEAR_ROOT}/src/Instrumentation/transponder.cxx"
    "${FLIGHTGEAR_ROOT}/src/Instrumentation/marker_beacon.cxx"
    "${FLIGHTGEAR_ROOT}/src/Instrumentation/dme.cxx"
    "${FLIGHTGEAR_ROOT}/src/Instrumentation/tcas.cxx"
    "${FLIGHTGEAR_ROOT}/src/Instrumentation/tacan.cxx"

    # PerformanceDB (requis par fgCreateSubsystems)
    "${FLIGHTGEAR_ROOT}/src/AIModel/performancedb.cxx"

    # Logger (FGLogger)
    "${FLIGHTGEAR_ROOT}/src/Main/logger.cxx"

    # Ephemeris
    "${FLIGHTGEAR_ROOT}/src/Environment/ephemeris.cxx"

    # AirportDynamicsManager
    "${FLIGHTGEAR_ROOT}/src/Airports/airportdynamicsmanager.cxx"

    # SGPerformanceMonitor (SimGear) - already in simgear_structure_objects
    # "${SIMGEAR_ROOT}/simgear/structure/SGPerfMon.cxx"

    # AI/Traffic/Multiplayer (requis par fgCreateSubsystems)
    "${FLIGHTGEAR_ROOT}/src/AIModel/AIManager.cxx"
    "${FLIGHTGEAR_ROOT}/src/AIModel/submodel.cxx"
    "${FLIGHTGEAR_ROOT}/src/MultiPlayer/multiplaymgr.cxx"
    "${FLIGHTGEAR_ROOT}/src/Traffic/TrafficMgr.cxx"
    "${FLIGHTGEAR_ROOT}/src/ATC/atc_mgr.cxx"

    # Canvas desactive sur Android (pas d'OpenVG) - canvas_mgr/gui_mgr omis.
    "${FLIGHTGEAR_ROOT}/src/Time/light.cxx"

    # Model / Aircraft
    "${FLIGHTGEAR_ROOT}/src/Model/modelmgr.cxx"
    "${FLIGHTGEAR_ROOT}/src/Model/acmodel.cxx"

    # Pull in all remaining FlightGear sources recursively so the link resolves
    # every symbol referenced by fg_init.cxx and friends. Entry-point files that
    # define main() or are #include'd directly are excluded.
    file(GLOB_RECURSE _FG_REMAINING "${FLIGHTGEAR_ROOT}/src/*.cxx" "${FLIGHTGEAR_ROOT}/src/*.cpp")
    list(FILTER _FG_REMAINING EXCLUDE REGEX "/(main|bootstrap|nasal-bin|fg_os_osgviewer|JSBSim|sentryIntegration|NasalUnitTesting)\\.c(xx|pp)$")
    list(APPEND FLIGHTGEAR_MAIN_SOURCES ${_FG_REMAINING})
    list(REMOVE_DUPLICATES FLIGHTGEAR_MAIN_SOURCES)
)
