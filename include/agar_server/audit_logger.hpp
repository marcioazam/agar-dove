#pragma once

#include <string>
#include <map>
#include <chrono>
#include <memory>
#include <vector>
#include <functional>

namespace agar_server {

enum class AuditEventType {
    AUTHENTICATION,
    AUTHORIZATION,
    DATA_ACCESS,
    SYSTEM_CHANGE,
    SECURITY_EVENT,
    COMPLIANCE_EVENT
};

enum class AuditSeverity {
    INFO,
    WARNING,
    ERROR,
    CRITICAL
};

struct AuditEvent {
    std::string event_id;
    AuditEventType event_type;
    AuditSeverity severity;
    std::string user_id;
    std::string session_id;
    std::string source_ip;
    std::string resource;
    std::string action;
    std::string outcome;
    std::chrono::system_clock::time_point timestamp;
    std::map<std::string, std::string> metadata;
    std::string digital_signature;
};

class AuditLogger {
public:
    struct Config {
        bool enabled = true;
        bool immutable_logging = true;
        bool encryption_enabled = true;
        std::string encryption_key_id;
        std::vector<std::string> destinations;
        std::chrono::hours retention_period{7 * 365 * 24}; // 7 years
    };

    explicit AuditLogger(const Config& config);
    ~AuditLogger();

    // Core logging methods
    void log_authentication_event(const std::string& user_id, 
                                 const std::string& action,
                                 const std::string& outcome,
                                 const std::map<std::string, std::string>& metadata = {});

    void log_authorization_event(const std::string& user_id,
                               const std::string& resource,
                               const std::string& action,
                               const std::string& outcome,
                               const std::map<std::string, std::string>& metadata = {});

    void log_data_access_event(const std::string& user_id,
                              const std::string& resource,
                              const std::string& action,
                              const std::map<std::string, std::string>& metadata = {});

    void log_system_change_event(const std::string& user_id,
                                const std::string& resource,
                                const std::string& change_type,
                                const std::map<std::string, std::string>& metadata = {});

    void log_security_event(const std::string& event_description,
                           AuditSeverity severity,
                           const std::map<std::string, std::string>& metadata = {});

    void log_compliance_event(const std::string& framework,
                             const std::string& control_id,
                             const std::string& status,
                             const std::map<std::string, std::string>& metadata = {});

    // Generic logging method
    void log_event(const AuditEvent& event);

    // Query methods
    std::vector<AuditEvent> query_events(const std::string& user_id,
                                        const std::chrono::system_clock::time_point& start_time,
                                        const std::chrono::system_clock::time_point& end_time);

    std::vector<AuditEvent> query_events_by_type(AuditEventType event_type,
                                                 const std::chrono::system_clock::time_point& start_time,
                                                 const std::chrono::system_clock::time_point& end_time);

    // Compliance reporting
    std::string generate_compliance_report(const std::string& framework,
                                          const std::chrono::system_clock::time_point& start_time,
                                          const std::chrono::system_clock::time_point& end_time);

    // Integrity verification
    bool verify_log_integrity(const std::string& event_id);
    std::vector<std::string> detect_tampering();

private:
    class Impl;
    std::unique_ptr<Impl> pimpl_;
};

// Compliance automation helper
class ComplianceAutomation {
public:
    struct ComplianceCheck {
        std::string control_id;
        std::string framework;
        std::string description;
        std::function<bool()> check_function;
        std::chrono::minutes check_frequency;
        std::chrono::system_clock::time_point last_check;
    };

    explicit ComplianceAutomation(std::shared_ptr<AuditLogger> audit_logger);

    void register_compliance_check(const ComplianceCheck& check);
    void run_compliance_checks();
    void schedule_compliance_checks();

    std::map<std::string, bool> get_compliance_status();
    std::string generate_compliance_dashboard();

private:
    std::shared_ptr<AuditLogger> audit_logger_;
    std::vector<ComplianceCheck> compliance_checks_;
};

} // namespace agar_server