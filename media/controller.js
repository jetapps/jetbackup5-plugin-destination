'use strict';

/*
 * GUI controller of the HelloWorld destination.
 *
 * How the JetBackup GUI uses this file:
 *  - When the user picks this destination type on the destination form, the GUI loads this file and registers
 *    ONLY the controllers whose name is "destination<id>" or starts with "destination<id>_", here
 *    "destinationHelloWorld" (and optional helpers such as "destinationHelloWorld_Advanced").
 *  - It then loads the translations of the "plugins-destination-<id>" namespace (your lang/<code>.json) and
 *    includes media/view.htm INSIDE the core destination form. The core form already has the name and owner
 *    fields and the Save button; Save sends saveData.options to JetBackup, which passes them to setData().
 *  - Scope values inherited from the core form:
 *      $scope.saveData.options  the options being edited (bind your fields to it)
 *      $scope.details           the saved destination (details._id is undefined while creating)
 *      $scope.publicDir         URL of this plugin's media/ directory (for images etc.)
 */

/**
 * RequireJS module: registers the controllers of this plugin on the JetBackup AngularJS app.
 *
 * @param {object} app The JetBackup AngularJS application module
 */
define(['app'], function(app) {

	/**
	 * Main controller of the destination fields: shows the core fields this destination needs and sets the
	 * defaults of a new destination.
	 *
	 * @param {object} $scope The view scope (inherits saveData and details from the core form)
	 */
	app.controller("destinationHelloWorld", ["$scope", function ($scope) {

		// Show or hide the core fields of the form:
		//   disklimit   - "Free Disk Space Limit" (useful only when getDiskInfo() returns sizes)
		//   threads     - "Maximum Concurrent Threads"
		//   object_lock - "Object Lock" (only when isObjectLockSupported() returns true)
		$scope.$emit('options', { disklimit: true, threads: true, object_lock: false });

		// Defaults for a new destination
		if($scope.saveData.options.path === undefined) $scope.saveData.options.path = '/';
		if($scope.details._id === undefined) $scope.saveData.threads = 150;
	}]);
});
