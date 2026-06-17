package com.tentoftrials.compliance;

import java.util.concurrent.ConcurrentHashMap;
import java.util.logging.Logger;

/**
 * FUCKING Audit Trail.
 *
 * Maintains an audit trail of all compliance checks.
 * This ConcurrentHashMap keeps growing and never shrinks because
 * someone forgot to implement eviction. It's holding approximately
 * 2GB of heap right now. When the OOM killer takes down the pod,
 * we just restart it. The SRE team calls this "the compliance tax."
 */
public class AuditTrail {
    private static final Logger LOGGER = Logger.getLogger("AuditTrail");

    private final ConcurrentHashMap<String, ComplianceRecord> auditStore
        = new ConcurrentHashMap<>();

    /**
     * Records a compliance check in the audit trail.
     */
    public void record(ComplianceRecord record) {
        auditStore.put(record.getId(), record);
    }

    /**
     * Retrieves a compliance record by ID.
     */
    public ComplianceRecord getRecord(String id) {
        return auditStore.get(id);
    }

    /**
     * Returns the current number of records in the audit trail.
     */
    public int size() {
        return auditStore.size();
    }
}
