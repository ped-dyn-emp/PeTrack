/*
 * PeTrack - Software for tracking pedestrians movement in videos
 * Copyright (C) 2026 Forschungszentrum Jülich GmbH, IAS-7
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "logger.h"

#include <QApplication>
#include <QtTest>
#include <catch2/catch_session.hpp>
#include <catch2/catch_test_case_info.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/reporters/catch_reporter_event_listener.hpp>
#include <catch2/reporters/catch_reporter_registrars.hpp>
#include <iostream>
#include <memory>
#include <opencv2/core/utils/logger.hpp>
#include <spdlog/sinks/ostream_sink.h>
#include <sstream>
#include <vector>

namespace
{
// All log output (spdlog default logger, the pMessageBox logger and Qt messages) is funnelled
// into this single buffer. The Catch listener below prints it only when a test case fails and
// discards it otherwise, so a passing run stays quiet.
std::ostringstream &logBuffer()
{
    static std::ostringstream buffer;
    return buffer;
}

// Replace the stdout sinks the loggers got from setupLogger() with one shared sink that writes
// into logBuffer(), route Qt's own messages through the same sink, and drop OpenCV's info logs.
void captureLogsIntoBuffer()
{
    auto sink = std::make_shared<spdlog::sinks::ostream_sink_mt>(logBuffer(), /*force_flush=*/true);

    // setupLogger() leaves the default logger with [stdout sink, ringbuffer sink]. The LogWindow
    // (built in the Petrack constructor) reads the ringbuffer at sinks()[1], so only swap the
    // stdout sink at index 0 and keep the ringbuffer in place.
    spdlog::default_logger()->sinks()[0] = sink;
    if(auto messageBoxLogger = spdlog::get(logger::MESSAGE_BOX_LOGGER_NAME))
    {
        messageBoxLogger->sinks()[0] = sink;
    }

    // Send Qt messages (e.g. QTimer warnings) through spdlog so they share the sink's lock and
    // land in the same buffer in order.
    qInstallMessageHandler(
        [](QtMsgType type, const QMessageLogContext &, const QString &msg)
        {
            auto level = spdlog::level::info;
            switch(type)
            {
                case QtDebugMsg:
                    level = spdlog::level::debug;
                    break;
                case QtInfoMsg:
                    level = spdlog::level::info;
                    break;
                case QtWarningMsg:
                    level = spdlog::level::warn;
                    break;
                case QtCriticalMsg:
                    level = spdlog::level::err;
                    break;
                case QtFatalMsg:
                    level = spdlog::level::critical;
                    break;
            }
            spdlog::log(level, "[Qt] {}", msg.toStdString());
        });

    cv::utils::logging::setLogLevel(cv::utils::logging::LOG_LEVEL_ERROR);
}

// Clears the buffer before each test case and, if the case failed, dumps the captured log to
// stderr under a header. On success the log is dropped, keeping the test output clean.
class LogOnFailureListener : public Catch::EventListenerBase
{
public:
    using Catch::EventListenerBase::EventListenerBase;

    void testCaseStarting(const Catch::TestCaseInfo & /*testInfo*/) override
    {
        logBuffer().str("");
        logBuffer().clear();
    }

    void testCaseEnded(const Catch::TestCaseStats &stats) override
    {
        if(stats.totals.assertions.failed == 0)
        {
            return;
        }
        const std::string captured = logBuffer().str();
        if(captured.empty())
        {
            return;
        }
        std::cerr << "--- log output of \"" << stats.testInfo->name << "\" ---\n" << captured;
        if(captured.back() != '\n')
        {
            std::cerr << '\n';
        }
        std::cerr << "--- end log output ---\n";
    }
};
} // namespace

CATCH_REGISTER_LISTENER(LogOnFailureListener)

int main(int argc, char *argv[])
{
    // always start unit tests as offscreen, so PMessageBox-es only log
    bool platformAlreadyGiven = false;
    for(int i = 0; i < argc; ++i)
    {
        if(qstrcmp("-platform", argv[i]) == 0)
        {
            platformAlreadyGiven = true;
        }
    }
    int    argc2;
    char **argv2;
    auto   args = std::vector<const char *>(argv, argv + argc);
    if(!platformAlreadyGiven)
    {
        args.push_back("-platform");
        args.push_back("offscreen");
        argc2 = argc + 2;
        argv2 = const_cast<char **>(args.data());
    }
    else
    {
        argc2 = argc;
        argv2 = argv;
    }
    logger::setupLogger();
    captureLogsIntoBuffer();

    QApplication a(argc2, argv2);

    QTEST_SET_MAIN_SOURCE_PATH
    const int result = Catch::Session().run(argc2, argv2);

    return (result < 0xff ? result : 0xff);
}