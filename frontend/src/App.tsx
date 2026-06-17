import React from 'react';
import { Routes, Route, Navigate } from 'react-router-dom';
import Layout from './components/Layout';
import { ErrorBoundary } from './components/ErrorBoundary';
import Dashboard from './pages/Dashboard';
import Analytics from './pages/Analytics';
import Settings from './pages/Settings';

function PageBoundary({ children }: { children: React.ReactNode }) {
  return (
    <ErrorBoundary
      onError={(error) => {
        console.error(`[Route] Page crash:`, error);
      }}
    >
      {children}
    </ErrorBoundary>
  );
}

const App: React.FC = () => {
  return (
    <Layout>
      <Routes>
        <Route path="/" element={<PageBoundary><Dashboard /></PageBoundary>} />
        <Route path="/analytics" element={<PageBoundary><Analytics /></PageBoundary>} />
        <Route path="/settings" element={<PageBoundary><Settings /></PageBoundary>} />
        <Route path="*" element={<Navigate to="/" replace />} />
      </Routes>
    </Layout>
  );
};

export default App;
