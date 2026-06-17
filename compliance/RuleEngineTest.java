package com.tentoftrials.compliance;

import static org.junit.jupiter.api.Assertions.*;

import java.util.HashMap;
import java.util.Map;

import org.junit.jupiter.api.Test;

public class RuleEngineTest {

    @Test
    void kycCheckFailsWhenStatusIsNull() {
        RuleEngine engine = new RuleEngine();
        Map<String, Object> data = new HashMap<>();
        data.put("user_id", "user-1");

        ComplianceResult result = engine.evaluate("KYC", data);

        assertFalse(result.isCompliant());
        assertTrue(result.getSummary().contains("KYC check failed"));
    }

    @Test
    void kycCheckFailsWhenPepFlagged() {
        RuleEngine engine = new RuleEngine();
        Map<String, Object> data = new HashMap<>();
        data.put("user_id", "user-2");
        data.put("kyc_status", "verified");
        data.put("is_pep", true);

        ComplianceResult result = engine.evaluate("KYC", data);

        assertFalse(result.isCompliant());
        assertTrue(result.getSummary().contains("PEP"));
    }

    @Test
    void amlCheckFailsForLargeTransaction() {
        RuleEngine engine = new RuleEngine();
        Map<String, Object> data = new HashMap<>();
        data.put("transaction_amount", 50000.00);

        ComplianceResult result = engine.evaluate("AML", data);

        assertFalse(result.isCompliant());
        assertTrue(result.getSummary().contains("AML threshold"));
    }

    @Test
    void unknownCheckTypePassesByDefault() {
        RuleEngine engine = new RuleEngine();
        Map<String, Object> data = new HashMap<>();

        ComplianceResult result = engine.evaluate("UNKNOWN_TYPE", data);

        assertTrue(result.isCompliant());
        assertEquals("Unknown check type: assuming compliant", result.getSummary());
    }
}
