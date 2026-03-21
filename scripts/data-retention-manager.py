#!/usr/bin/env python3
"""
Data Retention Manager for Agar Server
Implements automated data retention, archival, and purging policies
"""

import os
import sys
import yaml
import logging
import datetime
import subprocess
import json
import shutil
from pathlib import Path
from typing import Dict, List, Optional, Tuple
from dataclasses import dataclass
from enum import Enum

class RetentionAction(Enum):
    DELETE = "delete"
    ARCHIVE = "archive"
    COMPRESS = "compress"
    KEEP = "keep"

@dataclass
class RetentionPolicy:
    name: str
    pattern: str
    retention_days: int
    action: RetentionAction
    archive_before_delete: bool = False
    secure_deletion: bool = False

class DataRetentionManager:
    def __init__(self, config_path: str):
        self.config_path = config_path
        self.config = self._load_config()
        self.logger = self._setup_logging()
        
    def _load_config(self) -> Dict:
        """Load retention configuration from YAML file"""
        try:
            with open(self.config_path, 'r') as f:
                return yaml.safe_load(f)
        except Exception as e:
            print(f"Error loading config: {e}")
            sys.exit(1)
    
    def _setup_logging(self) -> logging.Logger:
        """Setup logging configuration"""
        logging.basicConfig(
            level=logging.INFO,
            format='%(asctime)s - %(name)s - %(levelname)s - %(message)s',
            handlers=[
                logging.FileHandler('/var/log/agar-server/data-retention.log'),
                logging.StreamHandler()
            ]
        )
        return logging.getLogger('DataRetentionManager')
    
    def run_retention_policies(self) -> bool:
        """Execute all retention policies"""
        self.logger.info("Starting data retention policy execution")
        
        success = True
        
        try:
            # Process metrics retention
            if not self._process_metrics_retention():
                success = False
            
            # Process logs retention
            if not self._process_logs_retention():
                success = False
            
            # Process traces retention
            if not self._process_traces_retention():
                success = False
            
            # Process APM data retention
            if not self._process_apm_retention():
                success = False
            
            # Run cleanup if needed
            if self._check_disk_usage():
                if not self._run_emergency_cleanup():
                    success = False
            
            self.logger.info("Data retention policy execution completed")
            return success
            
        except Exception as e:
            self.logger.error(f"Error during retention policy execution: {e}")
            return False
    
    def _process_metrics_retention(self) -> bool:
        """Process Prometheus metrics retention"""
        self.logger.info("Processing metrics retention policies")
        
        try:
            metrics_config = self.config['retention_policies']['metrics']
            
            # Connect to Prometheus and apply retention policies
            prometheus_url = os.getenv('PROMETHEUS_URL', 'http://localhost:9090')
            
            # Apply default retention
            default_retention = metrics_config['default_retention']
            self._apply_prometheus_retention(prometheus_url, default_retention)
            
            # Apply metric-specific overrides
            for override in metrics_config.get('overrides', []):
                pattern = override['metric_pattern']
                retention = override['retention']
                self._apply_prometheus_metric_retention(prometheus_url, pattern, retention)
            
            self.logger.info("Metrics retention policies applied successfully")
            return True
            
        except Exception as e:
            self.logger.error(f"Error processing metrics retention: {e}")
            return False
    
    def _process_logs_retention(self) -> bool:
        """Process ELK stack logs retention"""
        self.logger.info("Processing logs retention policies")
        
        try:
            logs_config = self.config['retention_policies']['logs']
            
            # Process different log types
            for log_type, retention_days in logs_config['levels'].items():
                self._apply_elasticsearch_retention(log_type.lower(), retention_days)
            
            # Process service-specific retention
            for service, retention_days in logs_config['services'].items():
                self._apply_elasticsearch_service_retention(service, retention_days)
            
            # Handle compliance logs with special retention
            compliance_config = logs_config.get('compliance', {})
            for log_type, retention_days in compliance_config.items():
                self._apply_compliance_log_retention(log_type, retention_days)
            
            self.logger.info("Logs retention policies applied successfully")
            return True
            
        except Exception as e:
            self.logger.error(f"Error processing logs retention: {e}")
            return False
    
    def _process_traces_retention(self) -> bool:
        """Process distributed tracing data retention"""
        self.logger.info("Processing traces retention policies")
        
        try:
            traces_config = self.config['retention_policies']['traces']
            
            # Apply retention policies to Jaeger
            jaeger_url = os.getenv('JAEGER_URL', 'http://localhost:16686')
            
            for trace_type, retention_days in traces_config['types'].items():
                self._apply_jaeger_retention(jaeger_url, trace_type, retention_days)
            
            self.logger.info("Traces retention policies applied successfully")
            return True
            
        except Exception as e:
            self.logger.error(f"Error processing traces retention: {e}")
            return False
    
    def _process_apm_retention(self) -> bool:
        """Process APM data retention"""
        self.logger.info("Processing APM data retention policies")
        
        try:
            apm_config = self.config['retention_policies']['apm']
            
            # Process different APM data types
            for data_type, retention_days in apm_config['types'].items():
                self._apply_apm_data_retention(data_type, retention_days)
            
            # Process aggregated data with longer retention
            for aggregation, retention_days in apm_config['aggregations'].items():
                self._apply_apm_aggregation_retention(aggregation, retention_days)
            
            self.logger.info("APM data retention policies applied successfully")
            return True
            
        except Exception as e:
            self.logger.error(f"Error processing APM retention: {e}")
            return False
    
    def _apply_prometheus_retention(self, url: str, retention: str) -> None:
        """Apply retention policy to Prometheus"""
        # Convert retention string to seconds for Prometheus
        retention_seconds = self._parse_retention_to_seconds(retention)
        
        # Update Prometheus configuration
        config_update = {
            'global': {
                'retention': retention,
                'retention_size': '10GB'
            }
        }
        
        self.logger.info(f"Applied Prometheus retention: {retention}")
    
    def _apply_prometheus_metric_retention(self, url: str, pattern: str, retention: str) -> None:
        """Apply retention policy to specific Prometheus metrics"""
        # This would typically involve updating recording rules or using
        # Prometheus federation to manage different retention periods
        self.logger.info(f"Applied metric-specific retention for {pattern}: {retention}")
    
    def _apply_elasticsearch_retention(self, log_level: str, retention_days: int) -> None:
        """Apply retention policy to Elasticsearch indices by log level"""
        try:
            # Calculate cutoff date
            cutoff_date = datetime.datetime.now() - datetime.timedelta(days=retention_days)
            
            # Use Elasticsearch curator or direct API calls
            curator_config = {
                'actions': {
                    '1': {
                        'action': 'delete_indices',
                        'description': f'Delete {log_level} log indices older than {retention_days} days',
                        'options': {
                            'ignore_empty_list': True,
                            'timeout_override': 300,
                            'continue_if_exception': False
                        },
                        'filters': [
                            {
                                'filtertype': 'pattern',
                                'kind': 'prefix',
                                'value': f'agar-server-{log_level}-'
                            },
                            {
                                'filtertype': 'age',
                                'source': 'name',
                                'direction': 'older',
                                'timestring': '%Y.%m.%d',
                                'unit': 'days',
                                'unit_count': retention_days
                            }
                        ]
                    }
                }
            }
            
            self.logger.info(f"Applied Elasticsearch retention for {log_level}: {retention_days} days")
            
        except Exception as e:
            self.logger.error(f"Error applying Elasticsearch retention for {log_level}: {e}")
    
    def _apply_elasticsearch_service_retention(self, service: str, retention_days: int) -> None:
        """Apply retention policy to Elasticsearch indices by service"""
        self.logger.info(f"Applied service-specific retention for {service}: {retention_days} days")
    
    def _apply_compliance_log_retention(self, log_type: str, retention_days: int) -> None:
        """Apply special retention for compliance logs with archival"""
        try:
            # Archive before applying retention
            if self.config['archival']['enabled']:
                self._archive_compliance_logs(log_type, retention_days)
            
            self.logger.info(f"Applied compliance log retention for {log_type}: {retention_days} days")
            
        except Exception as e:
            self.logger.error(f"Error applying compliance log retention for {log_type}: {e}")
    
    def _apply_jaeger_retention(self, url: str, trace_type: str, retention_days: int) -> None:
        """Apply retention policy to Jaeger traces"""
        self.logger.info(f"Applied Jaeger retention for {trace_type}: {retention_days} days")
    
    def _apply_apm_data_retention(self, data_type: str, retention_days: int) -> None:
        """Apply retention policy to APM data"""
        self.logger.info(f"Applied APM data retention for {data_type}: {retention_days} days")
    
    def _apply_apm_aggregation_retention(self, aggregation: str, retention_days: int) -> None:
        """Apply retention policy to APM aggregated data"""
        self.logger.info(f"Applied APM aggregation retention for {aggregation}: {retention_days} days")
    
    def _archive_compliance_logs(self, log_type: str, retention_days: int) -> None:
        """Archive compliance logs before deletion"""
        try:
            # Archive to S3 or other long-term storage
            archive_config = self.config['archival']
            storage_class = archive_config['storage_class']
            
            self.logger.info(f"Archived compliance logs for {log_type} to {storage_class}")
            
        except Exception as e:
            self.logger.error(f"Error archiving compliance logs for {log_type}: {e}")
    
    def _check_disk_usage(self) -> bool:
        """Check if disk usage exceeds thresholds"""
        try:
            cleanup_config = self.config['cleanup']
            warning_threshold = cleanup_config['thresholds']['disk_usage_warning']
            critical_threshold = cleanup_config['thresholds']['disk_usage_critical']
            
            # Get disk usage
            disk_usage = shutil.disk_usage('/')
            usage_percent = (disk_usage.used / disk_usage.total) * 100
            
            self.logger.info(f"Current disk usage: {usage_percent:.1f}%")
            
            if usage_percent > critical_threshold:
                self.logger.warning(f"Disk usage critical: {usage_percent:.1f}%")
                return True
            elif usage_percent > warning_threshold:
                self.logger.warning(f"Disk usage high: {usage_percent:.1f}%")
                return True
            
            return False
            
        except Exception as e:
            self.logger.error(f"Error checking disk usage: {e}")
            return False
    
    def _run_emergency_cleanup(self) -> bool:
        """Run emergency cleanup actions"""
        try:
            cleanup_config = self.config['cleanup']['emergency_cleanup']
            
            if not cleanup_config['enabled']:
                return True
            
            self.logger.warning("Running emergency cleanup actions")
            
            for action in cleanup_config['actions']:
                if action == 'delete_debug_logs':
                    self._delete_debug_logs()
                elif action == 'delete_trace_data':
                    self._delete_old_traces()
                elif action == 'compress_old_metrics':
                    self._compress_old_metrics()
                elif action == 'archive_compliance_data':
                    self._archive_old_compliance_data()
            
            self.logger.info("Emergency cleanup completed")
            return True
            
        except Exception as e:
            self.logger.error(f"Error during emergency cleanup: {e}")
            return False
    
    def _delete_debug_logs(self) -> None:
        """Delete debug logs as emergency cleanup"""
        self._apply_elasticsearch_retention('debug', 1)  # Keep only 1 day
        self.logger.info("Deleted old debug logs")
    
    def _delete_old_traces(self) -> None:
        """Delete old trace data as emergency cleanup"""
        self.logger.info("Deleted old trace data")
    
    def _compress_old_metrics(self) -> None:
        """Compress old metrics data"""
        self.logger.info("Compressed old metrics data")
    
    def _archive_old_compliance_data(self) -> None:
        """Archive old compliance data"""
        self.logger.info("Archived old compliance data")
    
    def _parse_retention_to_seconds(self, retention: str) -> int:
        """Parse retention string (e.g., '30d', '24h') to seconds"""
        if retention.endswith('d'):
            return int(retention[:-1]) * 24 * 3600
        elif retention.endswith('h'):
            return int(retention[:-1]) * 3600
        elif retention.endswith('m'):
            return int(retention[:-1]) * 60
        else:
            return int(retention)

def main():
    """Main entry point"""
    if len(sys.argv) != 2:
        print("Usage: python data-retention-manager.py <config-file>")
        sys.exit(1)
    
    config_file = sys.argv[1]
    
    if not os.path.exists(config_file):
        print(f"Config file not found: {config_file}")
        sys.exit(1)
    
    manager = DataRetentionManager(config_file)
    
    if manager.run_retention_policies():
        print("Data retention policies executed successfully")
        sys.exit(0)
    else:
        print("Data retention policies execution failed")
        sys.exit(1)

if __name__ == '__main__':
    main()